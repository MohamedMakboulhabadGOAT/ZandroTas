//-----------------------------------------------------------------------------
//
// Live playback of a per-tic input table while connected to a server.
//
// The table's first line belongs to the first tic on which the server lets the
// player move. A client can't know in advance which of its own tics that will
// be, so playback holds the table's opening movement through the countdown and
// waits until the server reports that the player moved. The reported position
// identifies the table line, which gives the offset between client tics and
// table lines. This has to happen before the first line on which the inputs
// change, which limits the ping that playback can work with.
//
// A table can consist of segments, one after every teleport that freezes the
// player. The server picks a random spot if a teleport has several, so a stage can
// have a segment for every spot. On maps with moving floors, it can also have one
// for every map tic on which the stage can start. Every segment is synchronized in
// the same way as the start of the run, during the freeze after the teleport.
//
// One press of "tas_run" is one attempt. It tells everyone on the server that the
// run is a TAS, declares the player ready to reset, and plays the table once the
// map has been reset.
//
//-----------------------------------------------------------------------------

#include <stdio.h>
#include <stdlib.h>

#include "c_cvars.h"
#include "c_dispatch.h"
#include "cl_main.h"
#include "d_event.h"
#include "d_net.h"
#include "d_player.h"
#include "doomstat.h"
#include "g_level.h"
#include "network.h"
#include "tas_playback.h"

EXTERN_CVAR( Int, cl_backupcommands )

// The input table that "tas_run" plays.
CVAR( String, tas_table, "drag_tas_inputs.csv", CVAR_ARCHIVE )

// The DRAG run goes straight east with strafe right held, so the player looks north-east.
// This applies to tables without a view_angle column.
static const angle_t DEFAULT_ANGLE = ANGLE_45;

// How far apart a table position and a server position may be. The table is rounded.
static const fixed_t POSITION_TOLERANCE = FRACUNIT / 50;

// The server's clock is compared with ours over this many updates.
static const int SERVER_LEADS = 70;

// Tics spent standing still first, so that the server takes over the angle. It
// ignores angle changes as long as the player strafes faster than SR40.
static const int SETTLE_TICS = 10;

// The same after a teleport. The freeze doesn't last much longer than the ping.
static const int TELEPORT_SETTLE_TICS = 3;

// Commands to wait for the end of a freeze when its length can't be measured, on top of the last one.
static const int FREEZE_MARGIN = 2;
static const int DEFAULT_FREEZE = 22;

// How many position updates a freeze with wind can last.
// HSM16 pushes the player back to the start before the freeze ends, so be generous.
static const int DRIFT_UPDATES = 400;

// How far the map time has to go back to count as a map reset.
static const int RESET_TICS = 10;

// How long to wait for the reset before asking again. Far longer than any ping, or it would reset the run.
static const int RESEND_TICS = 70;

// How many server updates the player may take to show up at the table's start position.
static const int START_UPDATES = 400;

// A small deviation often doesn't matter, so carry on. Farther off than this, the run is over.
static const fixed_t GIVE_UP_DISTANCE = 96 * FRACUNIT;

// How long to keep running at the end of a stage after leaving the table.
static const int LATE_TICS = 20;

struct TASLine
{
	int		forward;
	int		side;
	int		buttons;
	angle_t	angle;	// View angle while this line's inputs are applied.
	fixed_t	x, y;	// Position before this line's inputs.
};

struct TASSegment
{
	int				stage;			// 1 for the start of the run, then one more after every teleport.
	int				mapTic;			// Map tic of the first line, or -1 if it doesn't matter.
	int				period;			// If not 0, wait after the freeze for the next map tic that is mapTic plus a multiple of this.
	unsigned int	firstLine;
	unsigned int	numLines;
	unsigned int	openingLines;	// Number of lines before the inputs change for the first time.
	FString			name;
	int				freeze;			// Number of commands the server ignores before the first line, or -1 if it doesn't matter.
	bool			drifts;			// The player is moved during the freeze (wind), so the first line isn't at the landing spot.
	fixed_t			landX, landY;	// The landing spot, only used with "drifts".
};

enum ETASState
{
	TAS_OFF,
	TAS_ARMED,		// Waiting for the map to be reset.
	TAS_WAITING,	// At the start line, waiting for the server to let us move.
	TAS_PLAYING,
};

static TArray<TASLine>	g_Lines;
static TArray<TASSegment>	g_Segments;
static unsigned int		g_Segment;		// The segment that is being played or waited for.
static int				g_LastStage;
static ETASState		g_State = TAS_OFF;
static int				g_ArmedTic;
static int				g_ResetTic;	// When we last asked for the map reset.
static int				g_FirstTic;		// Client tic of the segment's first line.
static int				g_MapTicOffset;	// Map tic minus client tic, known once the first stage has started.
static bool				g_MapTicKnown;
static int				g_MapTicBase;	// Map tic minus server gametic.
static int				g_ServerLead[SERVER_LEADS];	// Server gametic minus client tic of the latest updates.
static int				g_NumServerLeads;
static int				g_LastFreeze;	// Length of the last measured freeze.
static int				g_StageFirstTic;	// Client tic of the first command after the teleport to this stage.
static unsigned int		g_LastServerUpdate;
static int				g_LastMapTime;	// Goes back when the map is reset.
static bool				g_AtStart;		// Whether the server has reported the table's start position.
static bool				g_OffTable;		// This stage left the table's positions, but may still make it.
static int				g_StartUpdates;	// Server updates received while waiting for that.
static bool				g_AnyLane;		// The table works from every start spot with its x, such as DRAG's lanes.
static fixed_t			g_LaneY;		// How far our start spot is from the table's in y.

//*****************************************************************************
//
static const TASLine &tas_Line( unsigned int segment, unsigned int line )
{
	return g_Lines[g_Segments[segment].firstLine + line];
}

//*****************************************************************************
//
static unsigned int tas_NumLines( void )
{
	return g_Segments[g_Segment].numLines;
}

//*****************************************************************************
//
// Whether the given position is the position before a segment line's inputs.
//
static bool tas_IsAtLine( unsigned int segment, unsigned int line, fixed_t x, fixed_t y )
{
	const TASLine &entry = tas_Line( segment, line );

	return ( abs( entry.x - x ) <= POSITION_TOLERANCE ) && ( abs( entry.y + g_LaneY - y ) <= POSITION_TOLERANCE );
}

//*****************************************************************************
//
static bool tas_HasSameInputs( const TASLine &a, const TASLine &b )
{
	return ( a.forward == b.forward ) && ( a.side == b.side ) && ( a.buttons == b.buttons ) && ( a.angle == b.angle );
}

//*****************************************************************************
//
static bool tas_IsBetween( fixed_t value, fixed_t a, fixed_t b )
{
	return ( value >= MIN( a, b ) - POSITION_TOLERANCE ) && ( value <= MAX( a, b ) + POSITION_TOLERANCE );
}

//*****************************************************************************
//
// Whether the player is at a segment's landing spot. Wind already moves the player
// in the tic after the teleport, so then it's anywhere from there to the first line.
//
static bool tas_IsAtLanding( unsigned int segment, fixed_t x, fixed_t y )
{
	const TASSegment &entry = g_Segments[segment];

	if ( entry.drifts == false )
		return tas_IsAtLine( segment, 0, x, y );

	return ( tas_IsBetween( x, entry.landX, tas_Line( segment, 0 ).x )) && ( tas_IsBetween( y, entry.landY, tas_Line( segment, 0 ).y ));
}

//*****************************************************************************
//
// Whether two segments can only be told apart after the start of the stage.
//
static bool tas_HasSameLanding( unsigned int a, unsigned int b )
{
	const TASSegment &first = g_Segments[a];
	const fixed_t x = first.drifts ? first.landX : tas_Line( a, 0 ).x;
	const fixed_t y = first.drifts ? first.landY : tas_Line( a, 0 ).y + g_LaneY;

	return ( first.stage == g_Segments[b].stage ) && ( tas_IsAtLanding( b, x, y )) && (( first.period > 0 ) || tas_HasSameInputs( tas_Line( a, 0 ), tas_Line( b, 0 )));
}

//*****************************************************************************
//
// Finds the segment of a stage that starts at the given position, and at the
// given map tic if there are several. Returns -1 if there is none.
//
static int tas_FindSegment( int stage, fixed_t x, fixed_t y, int mapTic )
{
	int best = -1, bestDistance = 0;

	for ( unsigned int i = 0; i < g_Segments.Size( ); i++ )
	{
		if (( g_Segments[i].stage != stage ) || ( tas_IsAtLanding( i, x, y ) == false ))
			continue;

		const int distance = ( g_Segments[i].mapTic < 0 ) ? 0 : abs( g_Segments[i].mapTic - mapTic );

		if (( best < 0 ) || ( distance < bestDistance ))
		{
			best = i;
			bestDistance = distance;
		}
	}

	return best;
}

//*****************************************************************************
//
static bool tas_LoadTable( const char *fileName )
{
	FILE *file = fopen( fileName, "r" );
	char line[512];

	if ( file == NULL )
	{
		Printf( "TAS: can't open %s.\n", fileName );
		return false;
	}

	g_Lines.Clear( );
	g_Segments.Clear( );
	g_LastStage = 1;
	g_AnyLane = true;

	while ( fgets( line, sizeof( line ), file ) != NULL )
	{
		int tic, mapTic, forward, side, yaw, jump, onGround, jumpCooldown, use = 0;
		double time, x, y, z, speed, speedZ, factor, angle;

		int stage, segmentTic, freeze = -1;
		double landX, landY;
		char name[64] = "";
		int period = 0;
		int segmentFields = sscanf( line, "segment,%d,%d/%d,%63[^,\r\n]", &stage, &segmentTic, &period, name );

		if ( segmentFields >= 3 )
			segmentFields--;
		else
			segmentFields = sscanf( line, "segment,%d,%d,%63[^,\r\n],%d,%lf,%lf", &stage, &segmentTic, name, &freeze, &landX, &landY );

		if ( segmentFields >= 2 )
		{
			TASSegment segment;
			segment.stage = stage;
			segment.mapTic = segmentTic;
			segment.period = MAX( period, 0 );
			segment.firstLine = g_Lines.Size( );
			segment.numLines = 0;
			segment.openingLines = 1;
			segment.name = name;
			segment.freeze = freeze;
			segment.drifts = ( segmentFields == 6 );
			segment.landX = segment.drifts ? static_cast<fixed_t>( landX * FRACUNIT ) : 0;
			segment.landY = segment.drifts ? static_cast<fixed_t>( landY * FRACUNIT ) : 0;
			g_Segments.Push( segment );
			g_LastStage = MAX( g_LastStage, stage );
			g_AnyLane = false;
			continue;
		}

		// The header and anything else that isn't a table line is skipped.
		const int fields = sscanf( line, "%d,%lf,%d,%d,%d,%d,%d,%lf,%lf,%lf,%lf,%lf,%d,%d,%lf,%lf,%d", &tic, &time, &mapTic,
			&forward, &side, &yaw, &jump, &x, &y, &z, &speed, &speedZ, &onGround, &jumpCooldown, &factor, &angle, &use );

		if ( fields < 9 )
			continue;

		// A table without segments is one segment, whatever the map tic.
		if ( g_Segments.Size( ) == 0 )
		{
			TASSegment segment;
			segment.stage = 1;
			segment.mapTic = -1;
			segment.period = 0;
			segment.freeze = -1;
			segment.drifts = false;
			segment.landX = segment.landY = 0;
			segment.firstLine = 0;
			segment.numLines = 0;
			segment.openingLines = 1;
			g_Segments.Push( segment );
		}

		TASSegment &current = g_Segments[g_Segments.Size( ) - 1];

		if ( tic != static_cast<int>( current.numLines ) + 1 )
		{
			Printf( "TAS: %s has a gap before run tic %d of segment %u.\n", fileName, tic, g_Segments.Size( ));
			fclose( file );
			return false;
		}

		// Angles are multiples of 1/65536 of a turn, like the turns in a ticcmd.
		const angle_t viewAngle = ( fields >= 16 ) ? static_cast<angle_t>( static_cast<int>( angle * 65536. / 360. + 0.5 )) << 16 : DEFAULT_ANGLE;

		if ( fields >= 16 )
			g_AnyLane = false;

		TASLine entry = { forward, side, ( jump ? BT_JUMP : 0 ) | (( use & 1 ) ? BT_USE : 0 ) | (( use & 2 ) ? BT_ATTACK : 0 ) | (( use & 4 ) ? BT_CROUCH : 0 ), viewAngle, static_cast<fixed_t>( x * FRACUNIT ), static_cast<fixed_t>( y * FRACUNIT ) };
		g_Lines.Push( entry );
		current.numLines++;
	}

	fclose( file );

	if ( g_Segments.Size( ) == 0 )
	{
		Printf( "TAS: no inputs loaded.\n" );
		return false;
	}

	for ( unsigned int i = 0; i < g_Segments.Size( ); i++ )
	{
		TASSegment &segment = g_Segments[i];

		if ( segment.numLines < 2 )
		{
			Printf( "TAS: segment %u (%s) has no inputs.\n", i + 1, segment.name.GetChars( ));
			return false;
		}

		while (( segment.openingLines < segment.numLines ) && ( tas_HasSameInputs( tas_Line( i, segment.openingLines ), tas_Line( i, 0 ))))
			segment.openingLines++;
	}

	for ( int stage = 1; stage <= g_LastStage; stage++ )
	{
		unsigned int i = 0;

		while (( i < g_Segments.Size( )) && ( g_Segments[i].stage != stage ))
			i++;

		if ( i == g_Segments.Size( ))
		{
			Printf( "TAS: %s has no segment for stage %d.\n", fileName, stage );
			return false;
		}
	}

	return true;
}

//*****************************************************************************
//
static void tas_SetInputs( ticcmd_t *cmd, int forward, int side, int buttons )
{
	cmd->ucmd.forwardmove = static_cast<short>( forward << 8 );
	cmd->ucmd.sidemove = static_cast<short>( side << 8 );
	cmd->ucmd.upmove = 0;
	cmd->ucmd.yaw = 0;
	cmd->ucmd.pitch = 0;
	cmd->ucmd.roll = 0;
	cmd->ucmd.buttons = buttons;
}

//*****************************************************************************
//
void TAS_BuildTiccmd( ticcmd_t *cmd, int tic )
{
	const player_t *player = &players[consoleplayer];

	if ( g_State == TAS_OFF )
		return;

	if ( NETWORK_GetState( ) != NETSTATE_CLIENT )
	{
		g_State = TAS_OFF;
		return;
	}

	if ( g_State == TAS_ARMED )
	{
		// The server's time updates can also move it back a little.
		if (( gamestate == GS_LEVEL ) && ( level.time > g_LastMapTime - RESET_TICS ))
		{
			g_LastMapTime = level.time;

			// Clients send commands without checking that they arrive, so ask again if nothing happened.
			// The server ignores it if it already knows that we are ready.
			if ( tic - g_ResetTic >= RESEND_TICS )
			{
				g_ResetTic = tic;
				AddCommandString( "pukename readytoreset" );
			}

			return;
		}

		g_LastMapTime = 0;
		g_State = TAS_WAITING;
		g_ArmedTic = tic;
		g_StageFirstTic = 0;
	}

	if (( gamestate != GS_LEVEL ) || ( player->mo == NULL ) || ( player->bSpectating ) || ( player->playerstate != PST_LIVE ))
	{
		g_ArmedTic = tic;
		return;
	}

	player->mo->pitch = 0;

	// Every line of this stage was sent, so the player is about to be teleported.
	if (( g_State == TAS_PLAYING ) && ( tic - g_FirstTic >= static_cast<int>( tas_NumLines( ))) && ( g_Segments[g_Segment].stage < g_LastStage ))
	{
		g_State = TAS_WAITING;
		g_StageFirstTic = tic;
		g_AtStart = false;
		g_StartUpdates = 0;
	}

	if ( g_State == TAS_WAITING )
	{
		// After a teleport, the segment isn't known before the server reports where we are.
		// The same goes for the start if it has several segments.
		const bool known = ( g_AtStart ) || ( g_Segments.Size( ) == 1 );
		const int settleTics = ( g_StageFirstTic != 0 ) ? TELEPORT_SETTLE_TICS : SETTLE_TICS;

		if ( known == false )
		{
			g_ArmedTic = tic;

			// Off the table, the teleporter may still be a few tics away.
			if (( g_OffTable ) && ( g_StageFirstTic != 0 ) && ( tic - g_StageFirstTic < LATE_TICS ))
			{
				const TASLine &last = tas_Line( g_Segment, tas_NumLines( ) - 1 );
				player->mo->angle = last.angle;
				tas_SetInputs( cmd, last.forward, last.side, 0 );
			}
			else
				tas_SetInputs( cmd, 0, 0, 0 );

			return;
		}

		// Some segments start at a fixed phase of the moving floors, long enough after the
		// teleport that the freeze is over. The map tic is known from the previous stages.
		if (( g_StageFirstTic != 0 ) && ( g_Segments[g_Segment].period > 0 ))
		{
			const int readyTic = MAX( g_StageFirstTic + g_LastFreeze + FREEZE_MARGIN, tic + 1 );
			int bestTic = 0;

			for ( unsigned int i = 0; i < g_Segments.Size( ); i++ )
			{
				if (( g_Segments[i].period == 0 ) || ( tas_HasSameLanding( g_Segment, i ) == false ))
					continue;

				const int period = g_Segments[i].period;
				const int late = ( readyTic + g_MapTicOffset - g_Segments[i].mapTic ) % period;
				const int startTic = readyTic + ( period - late ) % period;

				if (( bestTic == 0 ) || ( startTic < bestTic ))
				{
					bestTic = startTic;
					g_Segment = i;
				}
			}

			g_FirstTic = bestTic;
			g_State = TAS_PLAYING;
			player->mo->angle = tas_Line( g_Segment, 0 ).angle;
			tas_SetInputs( cmd, 0, 0, 0 );

			Printf( "TAS: stage %d (%s) starts at map tic %d, %d commands after the teleport.\n", g_Segments[g_Segment].stage,
				g_Segments[g_Segment].name.GetChars( ), g_FirstTic + g_MapTicOffset, g_FirstTic - g_StageFirstTic );
			return;
		}

		const TASLine &first = tas_Line( g_Segment, 0 );
		player->mo->angle = first.angle;

		if ( tic - g_ArmedTic < settleTics )
			tas_SetInputs( cmd, 0, 0, 0 );
		else
			tas_SetInputs( cmd, first.forward, first.side, first.buttons );

		return;
	}

	// Waiting for the first line's map tic.
	if ( tic < g_FirstTic )
	{
		player->mo->angle = tas_Line( g_Segment, 0 ).angle;
		tas_SetInputs( cmd, 0, 0, 0 );
		return;
	}

	const unsigned int line = tic - g_FirstTic;

	// Keep running past the end of the table, in case the finish line is a tic away.
	if ( line >= tas_NumLines( ))
	{
		// Without segments, the first line is the direction of the run.
		const TASLine &entry = tas_Line( g_Segment, ( g_Segments.Size( ) == 1 ) ? 0 : tas_NumLines( ) - 1 );
		player->mo->angle = tas_Line( g_Segment, tas_NumLines( ) - 1 ).angle;
		tas_SetInputs( cmd, entry.forward, entry.side, 0 );
		return;
	}

	const TASLine &entry = tas_Line( g_Segment, line );
	player->mo->angle = entry.angle;
	tas_SetInputs( cmd, entry.forward, entry.side, entry.buttons );
}

//*****************************************************************************
//
bool TAS_IsActive( void )
{
	return g_State != TAS_OFF;
}

//*****************************************************************************
//
static void tas_CheckPosition( unsigned int clientTic, fixed_t x, fixed_t y )
{
	const int next = static_cast<int>( clientTic ) - g_FirstTic + 1;

	if (( next <= 0 ) || ( next >= static_cast<int>( tas_NumLines( ))) || ( tas_IsAtLine( g_Segment, next, x, y )))
		return;

	const TASLine &line = tas_Line( g_Segment, next );
	const int stage = g_Segments[g_Segment].stage;

	// Reached the teleporter early.
	if (( g_OffTable ) && ( stage < g_LastStage ) && ( tas_FindSegment( stage + 1, x, y, clientTic + g_MapTicOffset ) >= 0 ))
	{
		g_State = TAS_WAITING;
		g_StageFirstTic = clientTic + 1;
		g_AtStart = false;
		g_StartUpdates = 0;
		return;
	}

	const bool giveUp = ( abs( line.x - x ) > GIVE_UP_DISTANCE ) || ( abs( line.y + g_LaneY - y ) > GIVE_UP_DISTANCE );

	if (( giveUp ) || ( g_OffTable == false ))
	{
		Printf( "TAS: off the table in stage %d at run tic %d, at (%.3f, %.3f) instead of (%.3f, %.3f). %s\n",
			stage, next, FIXED2FLOAT( x ), FIXED2FLOAT( y ), FIXED2FLOAT( line.x ), FIXED2FLOAT( line.y + g_LaneY ),
			giveUp ? "Use tas_run to try again." : "Carrying on." );
	}

	g_OffTable = true;

	if ( giveUp )
		g_State = TAS_OFF;
}

//*****************************************************************************
//
// Our clock and the server's drift apart by a tic now and then. Moving floors follow the
// server's, so measure the difference again with every update. After a lost packet the server
// runs our commands a tic late for up to a second, so the smallest difference is the normal one.
// A difference that shows up only once or twice comes from two commands in the same tic.
//
static void tas_MeasureServerClock( int lead )
{
	g_ServerLead[g_NumServerLeads++ % SERVER_LEADS] = lead;

	if ( g_MapTicKnown == false )
		return;

	const int count = MIN( g_NumServerLeads, SERVER_LEADS );
	const int needed = MIN( count, 5 );
	bool found = false;
	int lowest = 0;

	for ( int i = 0; i < count; i++ )
	{
		int same = 0;

		for ( int j = 0; j < count; j++ )
			same += ( g_ServerLead[j] <= g_ServerLead[i] );

		if (( same >= needed ) && (( found == false ) || ( g_ServerLead[i] < lowest )))
		{
			found = true;
			lowest = g_ServerLead[i];
		}
	}

	if ( found )
		g_MapTicOffset = lowest + g_MapTicBase;
}

//*****************************************************************************
//
void TAS_ServerUpdate( unsigned int clientTic, int serverGametic, fixed_t x, fixed_t y )
{
	if ((( g_State != TAS_WAITING ) && ( g_State != TAS_PLAYING )) || ( clientTic <= g_LastServerUpdate ))
		return;

	g_LastServerUpdate = clientTic;
	tas_MeasureServerClock( serverGametic - static_cast<int>( clientTic ));

	if ( g_State == TAS_WAITING )
	{
		const bool teleported = ( g_StageFirstTic != 0 );

		// These commands were sent before the teleport, so they still belong to the previous stage.
		if (( teleported ) && ( static_cast<int>( clientTic ) < g_StageFirstTic - 1 ))
		{
			tas_CheckPosition( clientTic, x, y );
			return;
		}

		const int stage = teleported ? g_Segments[g_Segment].stage + ( g_AtStart ? 0 : 1 ) : 1;

		if (( g_AnyLane ) && ( abs( g_Lines[0].x - x ) <= POSITION_TOLERANCE ))
			g_LaneY = y - g_Lines[0].y;

		if ( g_AtStart == false )
		{
			const int segment = tas_FindSegment( stage, x, y, clientTic + g_MapTicOffset );

			if ( segment >= 0 )
			{
				// After leaving the table, the teleport can be a few tics late.
				if (( g_OffTable ) && ( teleported ) && ( static_cast<int>( clientTic ) >= g_StageFirstTic ))
					g_StageFirstTic = clientTic + 1;

				g_OffTable = false;
				g_Segment = segment;
				g_AtStart = true;
				g_StartUpdates = 0;
				return;
			}

			// Not there yet, or the server put us on another spot.
			if ( ++g_StartUpdates >= START_UPDATES )
			{
				Printf( "TAS: you are at (%.2f, %.2f), but no segment of stage %d starts there, giving up.%s\n",
					FIXED2FLOAT( x ), FIXED2FLOAT( y ), stage, teleported ? "" : " The start spot depends on the player slot." );
				g_State = TAS_OFF;
			}

			return;
		}

		if (( g_Segments[g_Segment].drifts == false ) && ( tas_IsAtLanding( g_Segment, x, y )))
			return;

		// The position after a line's inputs is the position before the next line's.
		// All segments with this landing spot are possible until now, because the start
		// depends on the ping. The ones whose lines go through this position tell when it
		// was. Pick the one made for this length of the freeze, then for this map tic.
		int best = -1, bestNext = 0, bestFreeze = 0, bestTime = 0;
		bool drifts = false, tooLate = false;

		for ( unsigned int i = 0; i < g_Segments.Size( ); i++ )
		{
			if ( tas_HasSameLanding( g_Segment, i ) == false )
				continue;

			drifts |= g_Segments[i].drifts;

			unsigned int next = 1;

			while (( next < g_Segments[i].numLines ) && ( tas_IsAtLine( i, next, x, y ) == false ))
				next++;

			if ( next >= g_Segments[i].numLines )
				continue;

			const int firstTic = static_cast<int>( clientTic ) - static_cast<int>( next - 1 );

			// The inputs that were already sent can't be changed any more.
			if ( maketic - firstTic > static_cast<int>( g_Segments[i].openingLines ))
			{
				tooLate = true;
				continue;
			}

			const int freeze = (( teleported ) && ( g_Segments[i].freeze >= 0 )) ? abs( g_Segments[i].freeze - ( firstTic - g_StageFirstTic )) : 0;
			const int time = (( teleported ) && ( g_Segments[i].mapTic >= 0 )) ? abs( g_Segments[i].mapTic - ( firstTic + g_MapTicOffset )) : 0;

			if (( best < 0 ) || ( freeze < bestFreeze ) || (( freeze == bestFreeze ) && ( time < bestTime )))
			{
				best = i;
				bestNext = next;
				bestFreeze = freeze;
				bestTime = time;
			}
		}

		if ( best < 0 )
		{
			if ( tooLate )
			{
				Printf( "TAS: ping too high, more lines were sent before the start was known than have the same inputs.\n" );
			}
			else
			{
				// Wind moves the player during the freeze.
				if (( drifts ) && ( ++g_StartUpdates < DRIFT_UPDATES ))
					return;

				Printf( "TAS: the server's movement doesn't match stage %d (at %.3f, %.3f), giving up.\n", stage, FIXED2FLOAT( x ), FIXED2FLOAT( y ));
			}

			g_State = TAS_OFF;
			return;
		}

		g_Segment = best;
		g_FirstTic = static_cast<int>( clientTic ) - ( bestNext - 1 );

		// Lines up to and including this one were already sent with the opening inputs.
		const int sentLines = maketic - g_FirstTic;

		if ( teleported == false )
		{
			g_MapTicOffset = MAX( g_Segments[g_Segment].mapTic, 0 ) - g_FirstTic;
			g_MapTicBase = static_cast<int>( clientTic ) + g_MapTicOffset - serverGametic;
			g_MapTicKnown = true;
			g_NumServerLeads = 0;
		}
		else
			g_LastFreeze = g_FirstTic - g_StageFirstTic;

		if ( g_Segments.Size( ) == 1 )
			Printf( "TAS: started, %d of %u spare lines used.\n", sentLines, g_Segments[g_Segment].openingLines );
		else
			Printf( "TAS: stage %d (%s) started at map tic %d after a freeze of %d, made for %d and %d, %d of %u spare lines used.\n", stage, g_Segments[g_Segment].name.GetChars( ),
				g_FirstTic + g_MapTicOffset, teleported ? g_FirstTic - g_StageFirstTic : 0, g_Segments[g_Segment].mapTic, g_Segments[g_Segment].freeze, sentLines, g_Segments[g_Segment].openingLines );

		g_State = TAS_PLAYING;
		return;
	}

	const int next = static_cast<int>( clientTic ) - g_FirstTic + 1;

	if (( next >= static_cast<int>( tas_NumLines( ))) && ( g_Segments[g_Segment].stage == g_LastStage ))
	{
		if ( g_OffTable )
		{
			if ( next < static_cast<int>( tas_NumLines( )) + LATE_TICS )
				return;

			Printf( "TAS: all %u lines played, but off the table.\n", tas_NumLines( ));
			g_State = TAS_OFF;
			return;
		}

		Printf( "TAS: all %u lines played as planned.\n", tas_NumLines( ));
		g_State = TAS_OFF;
		return;
	}

	tas_CheckPosition( clientTic, x, y );
}

//*****************************************************************************
//
CCMD( tas_run )
{
	const player_t *player = &players[consoleplayer];

	if (( NETWORK_GetState( ) != NETSTATE_CLIENT ) || ( gamestate != GS_LEVEL ) || ( player->mo == NULL ) || ( player->bSpectating ))
	{
		Printf( "TAS: join the game on a server first.\n" );
		return;
	}

	g_State = TAS_OFF;

	if ( tas_LoadTable( tas_table ) == false )
		return;

	g_State = TAS_ARMED;
	g_LastMapTime = level.time;
	g_LastServerUpdate = 0;
	g_AtStart = false;
	g_StartUpdates = 0;
	g_OffTable = false;
	g_LaneY = 0;
	g_Segment = 0;
	g_StageFirstTic = 0;
	g_MapTicOffset = 0;
	g_MapTicKnown = false;
	g_NumServerLeads = 0;
	g_LastFreeze = DEFAULT_FREEZE;
	Printf( "TAS: %u lines in %u segments loaded, waiting for the map reset.\n", g_Lines.Size( ), g_Segments.Size( ));

	// One lost input ruins the run, so send every input several times.
	if ( cl_backupcommands < MAX_BACKUP_COMMANDS - 1 )
		cl_backupcommands = MAX_BACKUP_COMMANDS - 1;

	// Everyone on the server should know that this isn't played by hand.
	AddCommandString( "say \"[TAS] This is a tool-assisted run.\"" );
	g_ResetTic = maketic;
	AddCommandString( "pukename readytoreset" );
}

//*****************************************************************************
//
CCMD( tas_stop )
{
	g_State = TAS_OFF;
	Printf( "TAS: playback is off.\n" );
}
