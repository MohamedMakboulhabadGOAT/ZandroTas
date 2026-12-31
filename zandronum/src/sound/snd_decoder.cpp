// snd_decoder.cpp
// Decoders for the OpenAL sound renderer: WAV, FLAC, MP3 (dr_libs) and Ogg Vorbis (stb_vorbis).
// FMOD did this itself. Everything is decoded to 16-bit from a file in memory.

#include <stdlib.h>
#include <string.h>

#if !defined(NO_SOUND) && defined(NO_FMOD)

#define DR_WAV_IMPLEMENTATION
#define DR_WAV_NO_STDIO
#include "dr_wav.h"
#define DR_FLAC_IMPLEMENTATION
#define DR_FLAC_NO_STDIO
#include "dr_flac.h"
#define DR_MP3_IMPLEMENTATION
#define DR_MP3_NO_STDIO
#include "dr_mp3.h"
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "stb_vorbis.c"
#undef L
#undef C
#undef R

#include "doomtype.h"
#include "i_soundinternal.h"

// Reads frames as shorts and folds more than two channels down to the first two.
struct PCMDecoder : public SoundDecoder
{
	int Rate, Channels;
	size_t Pos, Length;

	PCMDecoder() : Rate(0), Channels(0), Pos(0), Length(0) {}
	virtual size_t readFrames(short *out, size_t frames) = 0;
	virtual bool seekFrame(size_t frame) = 0;

	void getInfo(int *samplerate, ChannelConfig *chans, SampleType *type)
	{
		*samplerate = Rate;
		*chans = Channels == 1 ? ChannelConfig_Mono : ChannelConfig_Stereo;
		*type = SampleType_Int16;
	}

	size_t read(char *buffer, size_t bytes)
	{
		const int outchans = Channels == 1 ? 1 : 2;
		const size_t frames = bytes / (2 * outchans);
		size_t total = 0;
		if (Channels <= 2)
		{
			while (total < frames)
			{
				size_t got = readFrames((short *)buffer + total * outchans, frames - total);
				if (got == 0) break;
				total += got;
			}
		}
		else
		{
			short tmp[8 * 128];
			while (total < frames)
			{
				size_t want = frames - total < 128 ? frames - total : 128;
				size_t got = readFrames(tmp, want);
				if (got == 0) break;
				for (size_t i = 0; i < got; ++i)
				{
					((short *)buffer)[(total + i) * 2] = tmp[i * Channels];
					((short *)buffer)[(total + i) * 2 + 1] = tmp[i * Channels + 1];
				}
				total += got;
			}
		}
		Pos += total;
		return total * 2 * outchans;
	}

	bool seek(size_t ms)
	{
		size_t frame = (size_t)((double)ms / 1000. * Rate);
		if (!seekFrame(frame)) return false;
		Pos = frame;
		return true;
	}

	size_t getSampleOffset() { return Pos; }
	size_t getSampleLength() { return Length; }
	bool usable() const { return Rate > 0 && Channels >= 1 && Channels <= 8; }
};

struct WavDecoder : public PCMDecoder
{
	drwav Wav; bool Open;
	WavDecoder(const BYTE *data, size_t len)
	{
		Open = !!drwav_init_memory(&Wav, data, len, NULL);
		if (Open) { Rate = Wav.sampleRate; Channels = Wav.channels; Length = (size_t)Wav.totalPCMFrameCount; }
	}
	~WavDecoder() { if (Open) drwav_uninit(&Wav); }
	size_t readFrames(short *out, size_t n) { return (size_t)drwav_read_pcm_frames_s16(&Wav, n, out); }
	bool seekFrame(size_t f) { return !!drwav_seek_to_pcm_frame(&Wav, f); }
};

struct FlacDecoder : public PCMDecoder
{
	drflac *Flac;
	FlacDecoder(const BYTE *data, size_t len)
	{
		Flac = drflac_open_memory(data, len, NULL);
		if (Flac != NULL) { Rate = Flac->sampleRate; Channels = Flac->channels; Length = (size_t)Flac->totalPCMFrameCount; }
	}
	~FlacDecoder() { if (Flac != NULL) drflac_close(Flac); }
	size_t readFrames(short *out, size_t n) { return (size_t)drflac_read_pcm_frames_s16(Flac, n, out); }
	bool seekFrame(size_t f) { return !!drflac_seek_to_pcm_frame(Flac, f); }
};

struct VorbisDecoder : public PCMDecoder
{
	stb_vorbis *Vorbis;
	VorbisDecoder(const BYTE *data, size_t len)
	{
		int err;
		Vorbis = stb_vorbis_open_memory(data, (int)len, &err, NULL);
		if (Vorbis != NULL)
		{
			stb_vorbis_info info = stb_vorbis_get_info(Vorbis);
			Rate = info.sample_rate; Channels = info.channels;
			Length = stb_vorbis_stream_length_in_samples(Vorbis);
		}
	}
	~VorbisDecoder() { if (Vorbis != NULL) stb_vorbis_close(Vorbis); }
	size_t readFrames(short *out, size_t n) { return stb_vorbis_get_samples_short_interleaved(Vorbis, Channels, out, (int)(n * Channels)); }
	bool seekFrame(size_t f) { return f == 0 ? !!stb_vorbis_seek_start(Vorbis) : !!stb_vorbis_seek(Vorbis, (unsigned int)f); }
};

struct Mp3Decoder : public PCMDecoder
{
	drmp3 Mp3; bool Open;
	Mp3Decoder(const BYTE *data, size_t len)
	{
		Open = !!drmp3_init_memory(&Mp3, data, len, NULL);
		// The length would need a pass over the whole file, and is only used for stats.
		if (Open) { Rate = Mp3.sampleRate; Channels = Mp3.channels; }
	}
	~Mp3Decoder() { if (Open) drmp3_uninit(&Mp3); }
	size_t readFrames(short *out, size_t n) { return (size_t)drmp3_read_pcm_frames_s16(&Mp3, n, out); }
	bool seekFrame(size_t f) { return !!drmp3_seek_to_pcm_frame(&Mp3, f); }
};

template<class T> static SoundDecoder *TryDecoder(const BYTE *data, size_t length)
{
	T *decoder = new T(data, length);
	if (decoder->usable()) return decoder;
	delete decoder;
	return NULL;
}

SoundDecoder *SoundDecoder::Create(const BYTE *data, size_t length)
{
	if (data == NULL || length < 12) return NULL;
	if (!memcmp(data, "RIFF", 4) || !memcmp(data, "FORM", 4)) return TryDecoder<WavDecoder>(data, length);
	if (!memcmp(data, "fLaC", 4)) return TryDecoder<FlacDecoder>(data, length);
	if (!memcmp(data, "OggS", 4)) return TryDecoder<VorbisDecoder>(data, length);
	// MP3 has no real signature: accept an ID3 tag or a layer III frame header at the start.
	if (!memcmp(data, "ID3", 3) || (data[0] == 0xFF && (data[1] & 0xE6) == 0xE2)) return TryDecoder<Mp3Decoder>(data, length);
	return NULL;
}

TArray<char> SoundDecoder::readAll()
{
	TArray<char> output;
	size_t total = 0, got;
	output.Resize(65536);
	while ((got = read(&output[(unsigned)total], output.Size() - total)) > 0)
	{
		total += got;
		if (output.Size() - total < 32768) output.Resize((unsigned)total * 2);
	}
	output.Resize((unsigned)total);
	return output;
}

const char *GetSampleTypeName(enum SampleType type)
{
	return type == SampleType_UInt8 ? "Unsigned 8-bit" : "Signed 16-bit";
}

const char *GetChannelConfigName(enum ChannelConfig chan)
{
	return chan == ChannelConfig_Mono ? "Mono" : "Stereo";
}

#endif
