//-----------------------------------------------------------------------------
//
// Live playback of a per-tic input table while connected to a server.
//
//-----------------------------------------------------------------------------

#ifndef __TAS_PLAYBACK_H__
#define __TAS_PLAYBACK_H__

#include "d_ticcmd.h"
#include "m_fixed.h"

// Called at the end of G_BuildTiccmd, before the ticcmd checksum is calculated.
void TAS_BuildTiccmd( ticcmd_t *cmd, int tic );

// Called whenever the server tells us where our player is after it processed
// our movement command from the given tic.
void TAS_ServerUpdate( unsigned int clientTic, int serverGametic, fixed_t x, fixed_t y );

// Whether the table decides our movement. The client's own copy of the freeze after
// a teleport starts late when that packet was lost, so it must not block the inputs.
bool TAS_IsActive( void );

#endif // __TAS_PLAYBACK_H__
