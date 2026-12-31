/*
===========================================================================

Return to Castle Wolfenstein single player GPL Source Code
Copyright (C) 1999-2010 id Software LLC, a ZeniMax Media company. 

This file is part of the Return to Castle Wolfenstein single player GPL Source Code (RTCW SP Source Code).  

RTCW SP Source Code is free software: you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation, either version 3 of the License, or
(at your option) any later version.

RTCW SP Source Code is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with RTCW SP Source Code.  If not, see <http://www.gnu.org/licenses/>.

In addition, the RTCW SP Source Code is also subject to certain additional terms. You should have received a copy of these additional terms immediately following the terms and conditions of the GNU General Public License which accompanied the RTCW SP Source Code.  If not, please request a copy in writing from id Software at the address below.

If you have questions concerning this license or the applicable additional terms, you may contact in writing id Software LLC, c/o ZeniMax Media Inc., Suite 120, Rockville, Maryland 20850 USA.

===========================================================================
*/

// cl_scrn.c -- master for refresh, status bar, console, chat, notify, etc

#include "client.h"

qboolean scr_initialized;           // ready to draw

cvar_t      *cl_timegraph;
cvar_t      *cl_debuggraph;
cvar_t      *cl_graphheight;
cvar_t      *cl_graphscale;
cvar_t      *cl_graphshift;

/*
================
SCR_DrawNamedPic

Coordinates are 640*480 virtual values
=================
*/
void SCR_DrawNamedPic( float x, float y, float width, float height, const char *picname ) {
	qhandle_t hShader;

	assert( width != 0 );

	hShader = re.RegisterShader( picname );
	SCR_AdjustFrom640( &x, &y, &width, &height );
	re.DrawStretchPic( x, y, width, height, 0, 0, 1, 1, hShader );
}


/*
================
SCR_AdjustFrom640

Adjusted for resolution and screen aspect ratio
================
*/
void SCR_AdjustFrom640( float *x, float *y, float *w, float *h ) {
	float xscale;
	float yscale;

#if 0
	// adjust for wide screens
	if ( cls.glconfig.vidWidth * 480 > cls.glconfig.vidHeight * 640 ) {
		*x += 0.5 * ( cls.glconfig.vidWidth - ( cls.glconfig.vidHeight * 640 / 480 ) );
	}
#endif

	// scale for screen sizes
	xscale = cls.glconfig.vidWidth / 640.0;
	yscale = cls.glconfig.vidHeight / 480.0;
	if ( x ) {
		*x *= xscale;
	}
	if ( y ) {
		*y *= yscale;
	}
	if ( w ) {
		*w *= xscale;
	}
	if ( h ) {
		*h *= yscale;
	}
}

/*
================
SCR_FillRect

Coordinates are 640*480 virtual values
=================
*/
void SCR_FillRect( float x, float y, float width, float height, const float *color ) {
	re.SetColor( color );

	SCR_AdjustFrom640( &x, &y, &width, &height );
	re.DrawStretchPic( x, y, width, height, 0, 0, 0, 0, cls.whiteShader );

	re.SetColor( NULL );
}


/*
================
SCR_DrawPic

Coordinates are 640*480 virtual values
=================
*/
void SCR_DrawPic( float x, float y, float width, float height, qhandle_t hShader ) {
	SCR_AdjustFrom640( &x, &y, &width, &height );
	re.DrawStretchPic( x, y, width, height, 0, 0, 1, 1, hShader );
}



/*
** SCR_DrawChar
** chars are drawn at 640*480 virtual screen size
*/
static void SCR_DrawChar( int x, int y, float size, int ch ) {
	int row, col;
	float frow, fcol;
	float ax, ay, aw, ah;

	ch &= 255;

	if ( ch == ' ' ) {
		return;
	}

	if ( y < -size ) {
		return;
	}

	ax = x;
	ay = y;
	aw = size;
	ah = size;
	SCR_AdjustFrom640( &ax, &ay, &aw, &ah );

	row = ch >> 4;
	col = ch & 15;

	frow = row * 0.0625;
	fcol = col * 0.0625;
	size = 0.0625;

	re.DrawStretchPic( ax, ay, aw, ah,
					   fcol, frow,
					   fcol + size, frow + size,
					   cls.charSetShader );
}

/*
** SCR_DrawSmallChar
** small chars are drawn at native screen resolution
*/
void SCR_DrawSmallChar( int x, int y, int ch ) {
	int row, col;
	float frow, fcol;
	float size;

	ch &= 255;

	if ( ch == ' ' ) {
		return;
	}

	if ( y < -SMALLCHAR_HEIGHT ) {
		return;
	}

	row = ch >> 4;
	col = ch & 15;

	frow = row * 0.0625;
	fcol = col * 0.0625;
	size = 0.0625;

	re.DrawStretchPic( x, y, SMALLCHAR_WIDTH, SMALLCHAR_HEIGHT,
					   fcol, frow,
					   fcol + size, frow + size,
					   cls.charSetShader );
}


/*
==================
SCR_DrawBigString[Color]

Draws a multi-colored string with a drop shadow, optionally forcing
to a fixed color.

Coordinates are at 640 by 480 virtual resolution
==================
*/
void SCR_DrawStringExt( int x, int y, float size, const char *string, float *setColor, qboolean forceColor,
		qboolean noColorEscape ) {
	vec4_t color;
	const char  *s;
	int xx;

	// draw the drop shadow
	color[0] = color[1] = color[2] = 0;
	color[3] = setColor[3];
	re.SetColor( color );
	s = string;
	xx = x;
	while ( *s ) {
		if ( !noColorEscape && Q_IsColorString( s ) ) {
			s += 2;
			continue;
		}
		SCR_DrawChar( xx + 2, y + 2, size, *s );
		xx += size;
		s++;
	}


	// draw the colored text
	s = string;
	xx = x;
	re.SetColor( setColor );
	while ( *s ) {
		if ( Q_IsColorString( s ) ) {
			if ( !forceColor ) {
				memcpy( color, g_color_table[ColorIndex( *( s + 1 ) )], sizeof( color ) );
				color[3] = setColor[3];
				re.SetColor( color );
			}
			if ( !noColorEscape ) {
				s += 2;
				continue;
			}
		}
		SCR_DrawChar( xx, y, size, *s );
		xx += size;
		s++;
	}
	re.SetColor( NULL );
}


void SCR_DrawBigString( int x, int y, const char *s, float alpha, qboolean noColorEscape ) {
	float color[4];

	color[0] = color[1] = color[2] = 1.0;
	color[3] = alpha;
	SCR_DrawStringExt( x, y, BIGCHAR_WIDTH, s, color, qfalse, noColorEscape );
}

void SCR_DrawBigStringColor( int x, int y, const char *s, vec4_t color, qboolean noColorEscape ) {
	SCR_DrawStringExt( x, y, BIGCHAR_WIDTH, s, color, qtrue, noColorEscape );
}


/*
==================
SCR_DrawSmallString[Color]

Draws a multi-colored string with a drop shadow, optionally forcing
to a fixed color.
==================
*/
void SCR_DrawSmallStringExt( int x, int y, const char *string, float *setColor, qboolean forceColor,
		qboolean noColorEscape ) {
	vec4_t color;
	const char  *s;
	int xx;

	// draw the colored text
	s = string;
	xx = x;
	re.SetColor( setColor );
	while ( *s ) {
		if ( Q_IsColorString( s ) ) {
			if ( !forceColor ) {
				memcpy( color, g_color_table[ColorIndex( *( s + 1 ) )], sizeof( color ) );
				color[3] = setColor[3];
				re.SetColor( color );
			}
			if ( !noColorEscape ) {
				s += 2;
				continue;
			}
		}
		SCR_DrawSmallChar( xx, y, *s );
		xx += SMALLCHAR_WIDTH;
		s++;
	}
	re.SetColor( NULL );
}



/*
** SCR_Strlen -- skips color escape codes
*/
static int SCR_Strlen( const char *str ) {
	const char *s = str;
	int count = 0;

	while ( *s ) {
		if ( Q_IsColorString( s ) ) {
			s += 2;
		} else {
			count++;
			s++;
		}
	}

	return count;
}

/*
** SCR_GetBigStringWidth
*/
int SCR_GetBigStringWidth( const char *str ) {
	return SCR_Strlen( str ) * BIGCHAR_WIDTH;
}


//===============================================================================

/*
=================
SCR_DrawDemoRecording
=================
*/
void SCR_DrawDemoRecording( void ) {
	char string[1024];
	int pos;

	if ( !clc.demorecording ) {
		return;
	}

	pos = FS_FTell( clc.demofile );
	sprintf( string, "RECORDING %s: %ik", clc.demoName, pos / 1024 );

	SCR_DrawStringExt( 320 - strlen( string ) * 4, 20, 8, string, g_color_table[7], qtrue, qfalse );
}

#ifdef USE_VOIP
/*
=================
SCR_DrawVoipMeter
=================
*/
void SCR_DrawVoipMeter( void ) {
	char	buffer[16];
	char	string[256];
	int limit, i;

	if (!cl_voipShowMeter->integer)
		return;  // player doesn't want to show meter at all.
	else if (!cl_voipSend->integer)
		return;  // not recording at the moment.
	else if (clc.state != CA_ACTIVE)
		return;  // not connected to a server.
	else if (!clc.voipEnabled)
		return;  // server doesn't support VoIP.
	else if (clc.demoplaying)
		return;  // playing back a demo.
	else if (!cl_voip->integer)
		return;  // client has VoIP support disabled.

	limit = (int) (clc.voipPower * 10.0f);
	if (limit > 10)
		limit = 10;

	for (i = 0; i < limit; i++)
		buffer[i] = '*';
	while (i < 10)
		buffer[i++] = ' ';
	buffer[i] = '\0';

	sprintf( string, "VoIP: [%s]", buffer );
	SCR_DrawStringExt( 320 - strlen( string ) * 4, 10, 8, string, g_color_table[7], qtrue, qfalse );
}
#endif

/*
===============================================================================

DEBUG GRAPH

===============================================================================
*/

static int current;
static float values[1024];

/*
==============
SCR_DebugGraph
==============
*/
void SCR_DebugGraph( float value ) {
	values[current] = value;
	current = (current + 1) % ARRAY_LEN(values);
}

/*
==============
SCR_DrawDebugGraph
==============
*/
void SCR_DrawDebugGraph( void ) {
	int a, x, y, w, i, h;
	float v;

	//
	// draw the graph
	//
	w = cls.glconfig.vidWidth;
	x = 0;
	y = cls.glconfig.vidHeight;
	re.SetColor( g_color_table[0] );
	re.DrawStretchPic( x, y - cl_graphheight->integer,
					   w, cl_graphheight->integer, 0, 0, 0, 0, cls.whiteShader );
	re.SetColor( NULL );

	for ( a = 0 ; a < w ; a++ )
	{
		i = (ARRAY_LEN(values)+current-1-(a % ARRAY_LEN(values))) % ARRAY_LEN(values);
		v = values[i];
		v = v * cl_graphscale->integer + cl_graphshift->integer;

		if ( v < 0 ) {
			v += cl_graphheight->integer * ( 1 + (int)( -v / cl_graphheight->integer ) );
		}
		h = (int)v % cl_graphheight->integer;
		re.DrawStretchPic( x + w - 1 - a, y - h, 1, h, 0, 0, 0, 0, cls.whiteShader );
	}
}

//=============================================================================


/*
===========================================================================
Japanese subtitles, exe side.

The cgame/UI VMs are not refreshed during cinematics (CA_CINEMATIC only
draws the movie), so subtitles are looked up in the sound entry points
(snd_main.c) and drawn here in SCR_DrawScreenField, which runs every
frame in every client state.

Data: text/jpsubtitles.dat inside sp_pak9.pk3, produced on the user's PC
by convert_jp.ps1 from their own copy of higesho's patch; no translation
data is shipped with this engine.
Format: u32 count, count * { u32 hash, u32 offset, u32 duration_ms },
NUL-terminated UTF-8 strings, lines separated by '\n'. Hash is FNV-1a 32
over the sound name, lowercased, '\\' -> '/'. Records sorted by hash.
===========================================================================
*/
#include "../jp_text.h"

#define JP_SUB_MAX_DATA ( 256 * 1024 )
#define JP_SUB_MAX_SFX  8192

static byte jpSubData[JP_SUB_MAX_DATA];
static int jpSubCount = 0;
static int jpSubNextLoadTry = 0;
static char jpSubSfxName[JP_SUB_MAX_SFX][96];
static char jpSubLastName[128] = "(none)";
static int jpSubLookups = 0;
static int jpSubHits = 0;
static int jpSubLastHit = 0;
static int jpSubRawCalls = 0;
static const char *jpSubText = NULL;
static int jpSubStartMs = 0;
static int jpSubDurationMs = 0;
static unsigned int jpSubCurrentHash = 0;
static qhandle_t jpSubShader = 0;
static cvar_t *cl_jpSubtitles;
static cvar_t *cl_jpSubDebug;

static unsigned int CL_JPSubRead32( const byte *p ) {
	return (unsigned int)p[0] | ( (unsigned int)p[1] << 8 ) |
	       ( (unsigned int)p[2] << 16 ) | ( (unsigned int)p[3] << 24 );
}

static unsigned int CL_JPSubHash( const char *name ) {
	unsigned int hash = 0x811c9dc5u;
	const unsigned char *s = (const unsigned char *)name;
	while ( *s ) {
		unsigned char c = *s++;
		if ( c == '\\' ) {
			c = '/';
		} else if ( c >= 'A' && c <= 'Z' ) {
			c += 'a' - 'A';
		}
		hash = ( hash ^ c ) * 0x01000193u;
	}
	return hash;
}

static void CL_JPSubLoad( void ) {
	void *buf = NULL;
	long len;
	int i, count;

	if ( jpSubCount > 0 || cls.realtime < jpSubNextLoadTry ) {
		return;
	}
	jpSubNextLoadTry = cls.realtime + 2000;
	len = FS_ReadFile( "text/jpsubtitles.dat", &buf );
	if ( len <= 4 || len > JP_SUB_MAX_DATA || !buf ) {
		if ( buf ) {
			FS_FreeFile( buf );
		}
		return;
	}
	count = (int)CL_JPSubRead32( (const byte *)buf );
	if ( count <= 0 || 4 + count * 12 > len ) {
		FS_FreeFile( buf );
		return;
	}
	for ( i = 0; i < count; i++ ) {
		const byte *rec = (const byte *)buf + 4 + i * 12;
		if ( CL_JPSubRead32( rec + 4 ) >= (unsigned int)len ) {
			FS_FreeFile( buf );
			return;
		}
	}
	memcpy( jpSubData, buf, len );
	FS_FreeFile( buf );
	jpSubCount = count;
}

static qboolean CL_JPSubLookup( unsigned int hash ) {
	int lo, hi;
	CL_JPSubLoad();
	if ( !jpSubCount ) {
		return qfalse;
	}
	lo = 0;
	hi = jpSubCount - 1;
	while ( lo <= hi ) {
		int mid = ( lo + hi ) / 2;
		const byte *rec = jpSubData + 4 + mid * 12;
		unsigned int h = CL_JPSubRead32( rec );
		if ( h == hash ) {
			int now = cls.realtime;
			/* do not restart the same line while it is showing
			   (looping sounds retrigger every frame) */
			if ( hash == jpSubCurrentHash && jpSubText &&
			     now - jpSubStartMs < jpSubDurationMs ) {
				return qtrue;
			}
			jpSubText = (const char *)( jpSubData + CL_JPSubRead32( rec + 4 ) );
			jpSubDurationMs = (int)CL_JPSubRead32( rec + 8 );
			if ( jpSubDurationMs < 1000 ) {
				jpSubDurationMs = 1000;
			}
			jpSubStartMs = now;
			jpSubCurrentHash = hash;
			return qtrue;
		} else if ( h < hash ) {
			lo = mid + 1;
		} else {
			hi = mid - 1;
		}
	}
	return qfalse;
}

/* try the name as-is, then common variants (sound/ prefix, .wav, basename) */
static qboolean CL_JPSubLookupName( const char *name ) {
	char buf[MAX_QPATH];
	int len;
	const char *base;

	if ( !name || !name[0] ) {
		return qfalse;
	}
	if ( CL_JPSubLookup( CL_JPSubHash( name ) ) ) {
		return qtrue;
	}
	len = strlen( name );
	if ( len > 4 && !Q_stricmp( name + len - 4, ".wav" ) ) {
		Q_strncpyz( buf, name, sizeof( buf ) );
		buf[len - 4] = '\0';
		if ( CL_JPSubLookup( CL_JPSubHash( buf ) ) ) {
			return qtrue;
		}
	} else if ( len + 5 < (int)sizeof( buf ) ) {
		Com_sprintf( buf, sizeof( buf ), "%s.wav", name );
		if ( CL_JPSubLookup( CL_JPSubHash( buf ) ) ) {
			return qtrue;
		}
	}
	if ( !Q_stricmpn( name, "sound/", 6 ) ) {
		if ( CL_JPSubLookupName( name + 6 ) ) {
			return qtrue;
		}
	} else {
		Com_sprintf( buf, sizeof( buf ), "sound/%s", name );
		if ( CL_JPSubLookup( CL_JPSubHash( buf ) ) ) {
			return qtrue;
		}
		len = strlen( buf );
		if ( len > 4 && !Q_stricmp( buf + len - 4, ".wav" ) ) {
			buf[len - 4] = '\0';
			if ( CL_JPSubLookup( CL_JPSubHash( buf ) ) ) {
				return qtrue;
			}
		} else if ( len + 5 < (int)sizeof( buf ) ) {
			Com_sprintf( buf, sizeof( buf ), "sound/%s.wav", name );
			if ( CL_JPSubLookup( CL_JPSubHash( buf ) ) ) {
				return qtrue;
			}
		}
	}
	base = strrchr( name, '/' );
	if ( base && base[1] && base + 1 != name ) {
		if ( CL_JPSubLookup( CL_JPSubHash( base + 1 ) ) ) {
			return qtrue;
		}
		Q_strncpyz( buf, base + 1, sizeof( buf ) );
		len = strlen( buf );
		if ( len > 4 && !Q_stricmp( buf + len - 4, ".wav" ) ) {
			buf[len - 4] = '\0';
			if ( CL_JPSubLookup( CL_JPSubHash( buf ) ) ) {
				return qtrue;
			}
		}
	}
	return qfalse;
}

void CL_JPSubtitle_OnRegisterSound( int handle, const char *name ) {
	if ( handle > 0 && handle < JP_SUB_MAX_SFX && name ) {
		Q_strncpyz( jpSubSfxName[handle], name, sizeof( jpSubSfxName[handle] ) );
	}
}

void CL_JPSubtitle_OnStartName( const char *name ) {
	if ( !name || !name[0] ) {
		return;
	}
	if ( cl_jpSubtitles && !cl_jpSubtitles->integer ) {
		return;
	}
	jpSubLookups++;
	Q_strncpyz( jpSubLastName, name, sizeof( jpSubLastName ) );
	jpSubLastHit = CL_JPSubLookupName( name );
	if ( jpSubLastHit ) {
		jpSubHits++;
	}
}

void CL_JPSubtitle_OnStartSound( int handle ) {
	if ( handle > 0 && handle < JP_SUB_MAX_SFX && jpSubSfxName[handle][0] ) {
		CL_JPSubtitle_OnStartName( jpSubSfxName[handle] );
	}
}

void CL_JPSubtitle_OnRawSamples( void ) {
	jpSubRawCalls++;
}

static int CL_JPSubLineChars( const char *s, int len ) {
	int chars = 0, i = 0;
	while ( i < len ) {
		int bytes;
		JP_DecodeUtf8( s + i, &bytes );
		if ( bytes < 1 ) {
			bytes = 1;
		}
		i += bytes;
		chars++;
	}
	return chars;
}

static void CL_JPSubDrawLine( float x, float y, float size, const char *s, int len ) {
	int i = 0;
	/* Re-register every time: a map change / vid_restart clears the
	   renderer's shader table, so a cached handle silently points at
	   some other texture afterwards (coloured squares). Registering an
	   existing shader is just a hash lookup. */
	jpSubShader = re.RegisterShaderNoMip( "jpfont/p0" );
	while ( i < len ) {
		int bytes, cp;
		cp = JP_DecodeUtf8( s + i, &bytes );
		if ( bytes < 1 ) {
			bytes = 1;
		}
		if ( cp < 128 ) {
			if ( cp != ' ' ) {
				/* shadow, then glyph, via the console charset */
				vec4_t black = { 0, 0, 0, 1 };
				vec4_t white = { 1, 1, 1, 1 };
				re.SetColor( black );
				SCR_DrawChar( (int)x + 1, (int)y + 1, size, cp );
				re.SetColor( white );
				SCR_DrawChar( (int)x, (int)y, size, cp );
				re.SetColor( NULL );
			}
			x += size * 0.55f;
		} else {
			int idx = JP_GlyphIndex( cp );
			if ( idx >= 0 && jpSubShader ) {
				float cs = 48.0f / 2048.0f;
				float u0 = ( idx % 42 ) * cs, v0 = ( idx / 42 ) * cs;
				float ax = x, ay = y, aw = size, ah = size;
				vec4_t black = { 0, 0, 0, 1 };
				vec4_t white = { 1, 1, 1, 1 };
				SCR_AdjustFrom640( &ax, &ay, &aw, &ah );
				re.SetColor( black );
				re.DrawStretchPic( ax + 2, ay + 2, aw, ah, u0, v0, u0 + cs, v0 + cs, jpSubShader );
				re.SetColor( white );
				re.DrawStretchPic( ax, ay, aw, ah, u0, v0, u0 + cs, v0 + cs, jpSubShader );
				re.SetColor( NULL );
			}
			x += size;
		}
		i += bytes;
	}
}

static void CL_JPSubtitle_Draw( void ) {
	int now, elapsed, totalLines, showLines, i;
	const char *s;
	float size, lineHeight, y;

	CL_JPSubLoad();
	if ( cl_jpSubDebug && cl_jpSubDebug->integer ) {
		char dbg[256];
		vec4_t dbgBg = { 0.0f, 0.0f, 0.0f, 0.7f };
		Com_sprintf( dbg, sizeof( dbg ),
			"JPSubEXE count=%i lookups=%i hits=%i lastHit=%i raw=%i state=%i last=%s",
			jpSubCount, jpSubLookups, jpSubHits, jpSubLastHit,
			jpSubRawCalls, (int)clc.state, jpSubLastName );
		SCR_FillRect( 0, 0, 640, 14, dbgBg );
		SCR_DrawStringExt( 4, 3, 8, dbg, g_color_table[3], qtrue, qtrue );
	}
	if ( !jpSubText || ( cl_jpSubtitles && !cl_jpSubtitles->integer ) ) {
		return;
	}
	now = cls.realtime;
	elapsed = now - jpSubStartMs;
	if ( elapsed < 0 || elapsed > jpSubDurationMs + 400 ) {
		jpSubText = NULL;
		jpSubCurrentHash = 0;
		return;
	}

	/* reveal lines progressively over the duration, weighted by length */
	totalLines = 1;
	for ( s = jpSubText; *s; s++ ) {
		if ( *s == '\n' ) {
			totalLines++;
		}
	}
	showLines = totalLines;
	if ( totalLines > 1 && elapsed < jpSubDurationMs ) {
		int totalChars = 0, acc = 0;
		for ( s = jpSubText; *s; s++ ) {
			if ( *s != '\n' ) {
				totalChars++;
			}
		}
		showLines = 1;
		s = jpSubText;
		for ( i = 0; i < totalLines - 1; i++ ) {
			int lineChars = 0;
			while ( *s && *s != '\n' ) {
				lineChars++;
				s++;
			}
			if ( *s == '\n' ) {
				s++;
			}
			acc += lineChars;
			if ( totalChars > 0 &&
			     elapsed * totalChars >= jpSubDurationMs * acc ) {
				showLines = i + 2;
			} else {
				break;
			}
		}
	}

	size = 18.0f;
	s = jpSubText;
	for ( i = 0; i < showLines; i++ ) {
		int l = 0, chars;
		while ( s[l] && s[l] != '\n' ) {
			l++;
		}
		chars = CL_JPSubLineChars( s, l );
		if ( chars > 0 && chars * size > 600.0f ) {
			size = 600.0f / chars;
		}
		s += l;
		if ( *s == '\n' ) {
			s++;
		}
	}
	lineHeight = size * 1.3f;
	y = 462.0f - showLines * lineHeight;
	s = jpSubText;
	for ( i = 0; i < showLines; i++ ) {
		int l = 0, chars;
		float w;
		while ( s[l] && s[l] != '\n' ) {
			l++;
		}
		chars = CL_JPSubLineChars( s, l );
		w = chars * size;
		CL_JPSubDrawLine( ( 640.0f - w ) / 2.0f, y, size, s, l );
		y += lineHeight;
		s += l;
		if ( *s == '\n' ) {
			s++;
		}
	}
}


/*
==================
SCR_Init
==================
*/
void SCR_Init( void ) {
	cl_timegraph = Cvar_Get( "timegraph", "0", CVAR_CHEAT );
	cl_debuggraph = Cvar_Get( "debuggraph", "0", CVAR_CHEAT );
	cl_graphheight = Cvar_Get( "graphheight", "32", CVAR_CHEAT );
	cl_graphscale = Cvar_Get( "graphscale", "1", CVAR_CHEAT );
	cl_graphshift = Cvar_Get( "graphshift", "0", CVAR_CHEAT );

	cl_jpSubtitles = Cvar_Get( "cg_jpSubtitles", "1", CVAR_ARCHIVE );
	cl_jpSubDebug = Cvar_Get( "cg_jpSubDebug", "0", 0 );

	scr_initialized = qtrue;
}


//=======================================================

/*
==================
SCR_DrawScreenField

This will be called twice if rendering in stereo mode
==================
*/
void SCR_DrawScreenField( stereoFrame_t stereoFrame ) {
	qboolean uiFullscreen;

	re.BeginFrame( stereoFrame );

	uiFullscreen = (uivm && VM_Call( uivm, UI_IS_FULLSCREEN ));

	// wide aspect ratio screens need to have the sides cleared
	// unless they are displaying game renderings
	if ( uiFullscreen || clc.state < CA_LOADING ) {
		if ( cls.glconfig.vidWidth * 480 > cls.glconfig.vidHeight * 640 ) {
			re.SetColor( g_color_table[0] );
			re.DrawStretchPic( 0, 0, cls.glconfig.vidWidth, cls.glconfig.vidHeight, 0, 0, 0, 0, cls.whiteShader );
			re.SetColor( NULL );
		}
	}

	// if the menu is going to cover the entire screen, we
	// don't need to render anything under it
	if ( uivm && !uiFullscreen ) {
		switch( clc.state ) {
		default:
			Com_Error( ERR_FATAL, "SCR_DrawScreenField: bad clc.state" );
			break;
		case CA_CINEMATIC:
			SCR_DrawCinematic();
			break;
		case CA_DISCONNECTED:
			// force menu up
			S_StopAllSounds();
			VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_MAIN );
			break;
		case CA_CONNECTING:
		case CA_CHALLENGING:
		case CA_CONNECTED:
			// connecting clients will only show the connection dialog
			// refresh to update the time
			VM_Call( uivm, UI_REFRESH, cls.realtime );
			VM_Call( uivm, UI_DRAW_CONNECT_SCREEN, qfalse );
			break;
//			// Ridah, if the cgame is valid, fall through to there
//			if (!cls.cgameStarted || !com_sv_running->integer) {
//				// connecting clients will only show the connection dialog
//				VM_Call( uivm, UI_DRAW_CONNECT_SCREEN, qfalse );
//				break;
//			}
		case CA_LOADING:
		case CA_PRIMED:
			// draw the game information screen and loading progress
			CL_CGameRendering( stereoFrame );

			// also draw the connection information, so it doesn't
			// flash away too briefly on local or lan games
			//if (!com_sv_running->value || Cvar_VariableIntegerValue("sv_cheats"))	// Ridah, don't draw useless text if not in dev mode
			VM_Call( uivm, UI_REFRESH, cls.realtime );
			VM_Call( uivm, UI_DRAW_CONNECT_SCREEN, qtrue );
			break;
		case CA_ACTIVE:
			/* JP: the briefing menu is activated while loading
			   (CG_DrawInformation) and, on a savegame load, is
			   never closed (no pregame menu follows). It is not
			   painted in CA_ACTIVE without KEYCATCH_UI, but it
			   stays the active menu, so the pad-key forwarding
			   in CL_KeyDownEvent ate A/B (+moveup/+movedown)
			   as ENTER/ESC until B had been pressed a few times
			   to close it. Keyboard jump still worked. Close
			   the stale briefing once play is active; a real
			   mission-start briefing is the pregame menu, which
			   sets KEYCATCH_UI. */
			if ( uivm && !( Key_GetCatcher( ) & KEYCATCH_UI ) &&
			     VM_Call( uivm, UI_GET_ACTIVE_MENU ) == UIMENU_BRIEFING ) {
				VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_NONE );
			}
			// always supply STEREO_CENTER as vieworg offset is now done by the engine.
			CL_CGameRendering( stereoFrame );
			SCR_DrawDemoRecording();
#ifdef USE_VOIP
			SCR_DrawVoipMeter();
#endif
			break;
		}
	}

	// the menu draws next
	if ( Key_GetCatcher( ) & KEYCATCH_UI && uivm ) {
		VM_Call( uivm, UI_REFRESH, cls.realtime );
	}

	// Japanese subtitles draw in every state (incl. cinematic,
	// where neither cgame nor UI is refreshed)
	CL_JPSubtitle_Draw();

	// console draws next
	Con_DrawConsole();

	// debug graph can be drawn on top of anything
	if ( cl_debuggraph->integer || cl_timegraph->integer || cl_debugMove->integer ) {
		SCR_DrawDebugGraph();
	}
}

/*
==================
SCR_UpdateScreen

This is called every frame, and can also be called explicitly to flush
text to the screen.
==================
*/
void SCR_UpdateScreen( void ) {
	static int recursive;

	if ( !scr_initialized ) {
		return;             // not initialized yet
	}

	if ( ++recursive > 2 ) {
		Com_Error( ERR_FATAL, "SCR_UpdateScreen: recursively called" );
	}
	recursive = 1;

	// If there is no VM, there are also no rendering commands issued. Stop the renderer in
	// that case.
	if( uivm || com_dedicated->integer )
	{
		// XXX
		int in_anaglyphMode = Cvar_VariableIntegerValue("r_anaglyphMode");
		// if running in stereo, we need to draw the frame twice
		if ( cls.glconfig.stereoEnabled || in_anaglyphMode) {
			SCR_DrawScreenField( STEREO_LEFT );
			SCR_DrawScreenField( STEREO_RIGHT );
		} else {
			SCR_DrawScreenField( STEREO_CENTER );
		}

		if ( com_speeds->integer ) {
			re.EndFrame( &time_frontend, &time_backend );
		} else {
			re.EndFrame( NULL, NULL );
		}
	}

	recursive = 0;
}
