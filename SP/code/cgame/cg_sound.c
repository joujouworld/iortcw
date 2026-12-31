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

// Ridah, cg_sound.c - parsing and use of sound script files

#include "cg_local.h"
#include "../ui/ui_shared.h"


// we have to define these static lists, since we can't alloc memory within the cgame

soundScript_t*      hashTable[FILE_HASH_SIZE];
soundScript_t soundScripts[MAX_SOUND_SCRIPTS];
int numSoundScripts = 0;
soundScriptSound_t soundScriptSounds[MAX_SOUND_SCRIPT_SOUNDS];
int numSoundScriptSounds = 0;

/*
================
return a hash value for the filename
================
*/
static long generateHashValue( const char *fname ) {
	int i;
	long hash;
	char letter;

	hash = 0;
	i = 0;
	while ( fname[i] != '\0' ) {
		letter = tolower( fname[i] );
		if ( letter == '.' ) {
			break;                          // don't include extension
		}
		if ( letter == '\\' ) {
			letter = '/';                   // damn path names
		}
		hash += (long)( letter ) * ( i + 119 );
		i++;
	}
	hash &= ( FILE_HASH_SIZE - 1 );
	return hash;
}

/*
==============
CG_SoundScriptPrecache

  returns the index+1 of the script in the global list, for fast calling
==============
*/
int CG_SoundScriptPrecache( const char *name ) {
	soundScriptSound_t *scriptSound;
	long hash;
	char *s;
	soundScript_t   *sound;
	byte buf[1024];

	if ( !name || !name[0] ) {
		return 0;
	}

	hash = generateHashValue( name );

	s = (char *)name;
	sound = hashTable[hash];
	while ( sound ) {
		if ( !Q_strcasecmp( s, sound->name ) ) {
			// found a match, precache these sounds
			scriptSound = sound->soundList;
			if ( !sound->streaming ) {
				while ( scriptSound ) {
					scriptSound->sfxHandle = trap_S_RegisterSound( scriptSound->filename );
					scriptSound = scriptSound->next;
				}
			} else /*if (cg_buildScript.integer)*/ {    // RF, 11/6/01 enabled this permanently so that streaming sounds get touched within file system on startup
				while ( scriptSound ) {
					// just open the file so it gets copied to the build dir
					fileHandle_t f;
					trap_FS_FOpenFile( scriptSound->filename, &f, FS_READ );
					// read a few bytes so the operating system does a better job of caching it for us
					trap_FS_Read( buf, sizeof( buf ), f );
					trap_FS_FCloseFile( f );
					scriptSound = scriptSound->next;
				}
			}
			return sound->index + 1;
		}
		sound = sound->nextHash;
	}

	return 0;
}

/*
==============
CG_SoundPickOldestRandomSound
==============
*/
void CG_SoundPickOldestRandomSound( soundScript_t *sound, vec3_t org, int entnum ) {
	int oldestTime = 0; // TTimo: init
	soundScriptSound_t *oldestSound;
	soundScriptSound_t *scriptSound;
	vec3_t eOrg;

	oldestSound = NULL;
	scriptSound = sound->soundList;
	while ( scriptSound ) {
		if ( !oldestSound || ( scriptSound->lastPlayed < oldestTime ) ) {
			oldestTime = scriptSound->lastPlayed;
			oldestSound = scriptSound;
		}
		scriptSound = scriptSound->next;
	}

	if ( oldestSound ) {
		// play this sound
		if ( !oldestSound->sfxHandle ) {
			oldestSound->sfxHandle = trap_S_RegisterSound( oldestSound->filename );
		}
		if ( sound->attenuation ) {
			trap_S_StartSound( org, entnum, sound->channel, oldestSound->sfxHandle );
		} else {
			trap_S_StartLocalSound( oldestSound->sfxHandle, sound->channel );
		}
		oldestSound->lastPlayed = cg.time;
		//
		// shake the view?
		if ( sound->shakeScale ) {
			// get the origin
			if ( org ) {
				VectorCopy( org, eOrg );
			} else {
				VectorCopy( cg_entities[entnum].lerpOrigin, eOrg );
			}
			//
			// start the shaker
			CG_StartShakeCamera( sound->shakeScale, sound->shakeDuration, eOrg, sound->shakeRadius );
		}
	} else {
		CG_Error( "Unable to locate a valid sound for soundScript: %s\n", sound->name );
	}
}

/*
==============
CG_SoundPlaySoundScript

  returns qtrue is a script is found
==============
*/
qboolean CG_SoundPlaySoundScript( const char *name, vec3_t org, int entnum ) {
	long hash;
	char *s;
	soundScript_t   *sound;

	if ( !name || !name[0] ) {
		return qfalse;
	}

	hash = generateHashValue( name );

	s = (char *)name;
	sound = hashTable[hash];
	while ( sound ) {
		if ( !Q_strcasecmp( s, sound->name ) ) {
			// found a match, pick the oldest sound
			CG_SoundPickOldestRandomSound( sound, org, entnum );
			return qtrue;
		}
		sound = sound->nextHash;
	}

	//CG_Printf( S_COLOR_RED "CG_SoundPlaySoundScript: cannot find sound script '%s'\n", name );
	return qfalse;
}

/*
==============
CG_SoundPlayIndexedScript

  returns qtrue is a script is found
==============
*/
void CG_SoundPlayIndexedScript( int index, vec3_t org, int entnum ) {
	soundScript_t   *sound;

	if ( !index ) {
		return;
	}

	if ( index > numSoundScripts ) {
		return;
	}

	sound = &soundScripts[index - 1];
	// pick the oldest sound
	CG_SoundPickOldestRandomSound( sound, org, entnum );
}

/*
===============
CG_SoundParseSounds
===============
*/
static void CG_SoundParseSounds( char *filename, char *buffer ) {
	char *token, **text;
	long hash;
	soundScript_t sound;                // the current sound being read
	soundScriptSound_t  *scriptSound;
	qboolean inSound, wantSoundName;

	inSound = qfalse;
	wantSoundName = qtrue;
	text = &buffer;

	while ( 1 ) {
		token = COM_ParseExt( text, qtrue );
		if ( !token[0] ) {
			if ( inSound ) {
				CG_Error( "no concluding '}' in sound %s, file %s\n", sound.name, filename );
			}
			return;
		}
		if ( !Q_strcasecmp( token, "{" ) ) {
			if ( inSound ) {
				CG_Error( "no concluding '}' in sound %s, file %s\n", sound.name, filename );
			}
			if ( wantSoundName ) {
				CG_Error( "'{' found but not expected, after %s, file %s\n", sound.name, filename );
			}
			inSound = qtrue;
			continue;
		}
		if ( !Q_strcasecmp( token, "}" ) ) {
			if ( !inSound ) {
				CG_Error( "'}' unexpected after sound %s, file %s\n", sound.name, filename );
			}

			// end of a sound, copy it to the global list and stick it in the hashTable
			hash = generateHashValue( sound.name );
			sound.nextHash = hashTable[hash];
			soundScripts[numSoundScripts] = sound;
			hashTable[hash] = &soundScripts[numSoundScripts++];

			if ( numSoundScripts == MAX_SOUND_SCRIPTS ) {
				CG_Error( "MAX_SOUND_SCRIPTS exceeded.\nReduce number of sound scripts.\n" );
			}

			inSound = qfalse;
			wantSoundName = qtrue;
			continue;
		}
		if ( !inSound ) {
			// this is the identifier for a new sound
			if ( !wantSoundName ) {
				CG_Error( "'%s' unexpected after sound %s, file %s\n", token, sound.name, filename );
			}
			memset( &sound, 0, sizeof( sound ) );
			Q_strncpyz( sound.name, token, sizeof( sound.name ) );
			wantSoundName = qfalse;
			sound.index = numSoundScripts;
			// setup the new sound defaults
			sound.channel = CHAN_AUTO;
			sound.attenuation = 1;  // default to fade away with distance (for streaming sounds)
			//
			continue;
		}

		// we are inside a sound script

		if ( !Q_strcasecmp( token, "channel" ) ) {
			// ignore this now, just look for the channel identifiers explicitly
			continue;
		}
		if ( !Q_strcasecmp( token, "local" ) ) {
			sound.channel = CHAN_LOCAL;
			continue;
		} else if ( !Q_strcasecmp( token, "announcer" ) ) {
			sound.channel = CHAN_ANNOUNCER;
			continue;
		} else if ( !Q_strcasecmp( token, "body" ) ) {
			sound.channel = CHAN_BODY;
			continue;
		} else if ( !Q_strcasecmp( token, "voice" ) ) {
			sound.channel = CHAN_VOICE;
			continue;
		} else if ( !Q_strcasecmp( token, "weapon" ) ) {
			sound.channel = CHAN_WEAPON;
			continue;
		} else if ( !Q_strcasecmp( token, "item" ) ) {
			sound.channel = CHAN_ITEM;
			continue;
		} else if ( !Q_strcasecmp( token, "auto" ) ) {
			sound.channel = CHAN_AUTO;
			continue;
		}
		if ( !Q_strcasecmp( token, "global" ) ) {
			sound.attenuation = 0;
			continue;
		}
		if ( !Q_strcasecmp( token, "streaming" ) ) {
			sound.streaming = qtrue;
			continue;
		}
		if ( !Q_strcasecmp( token, "looping" ) ) {
			sound.looping = qtrue;
			continue;
		}
		if ( !Q_strcasecmp( token, "shake" ) ) {
			token = COM_ParseExt( text, qfalse );
			sound.shakeScale = atof( token );
			token = COM_ParseExt( text, qfalse );
			sound.shakeRadius = atof( token );
			token = COM_ParseExt( text, qfalse );
			if ( !token[0] ) {
				sound.shakeDuration = 350 + 900 * ( sound.shakeScale * sound.shakeScale );
			} else {
				sound.shakeDuration = atoi( token );
			}
		}
		if ( !Q_strcasecmp( token, "sound" ) ) {
			// grab a free scriptSound
			scriptSound = &soundScriptSounds[numSoundScriptSounds++];

			if ( numSoundScripts == MAX_SOUND_SCRIPT_SOUNDS ) {
				CG_Error( "MAX_SOUND_SCRIPT_SOUNDS exceeded.\nReduce number of sound scripts.\n" );
			}

			token = COM_ParseExt( text, qtrue );
			Q_strncpyz( scriptSound->filename, token, sizeof( scriptSound->filename ) );
			scriptSound->lastPlayed = 0;
			scriptSound->sfxHandle = 0;
			scriptSound->next = sound.soundList;
			sound.soundList = scriptSound;
			continue;
		}
	}
}

/*
===============
CG_SoundLoadSoundFiles
===============
*/
#define MAX_SOUND_FILES     128
#define MAX_BUFFER          20000
static void CG_SoundLoadSoundFiles( void ) {
	char soundFiles[MAX_SOUND_FILES][MAX_QPATH];
	char buffer[MAX_BUFFER];
	char *text;
	char filename[MAX_QPATH];
	fileHandle_t f;
	int numSounds;
	int i, len;
	char *token;

	// scan for sound files
	Com_sprintf( filename, MAX_QPATH, "sound/scripts/filelist.txt" );
	len = trap_FS_FOpenFile( filename, &f, FS_READ );
	if ( len <= 0 ) {
		CG_Printf( S_COLOR_RED "WARNING: no sound files found (filelist.txt not found in sound/scripts)\n" );
		return;
	}
	if ( len > MAX_BUFFER ) {
		CG_Error( "%s is too big, make it smaller (max = %i bytes)\n", filename, MAX_BUFFER );
	}
	// load the file into memory
	trap_FS_Read( buffer, len, f );
	buffer[len] = 0;
	trap_FS_FCloseFile( f );
	// parse the list
	text = buffer;
	numSounds = 0;
	while ( 1 ) {
		token = COM_ParseExt( &text, qtrue );
		if ( !token[0] ) {
			break;
		}
		Com_sprintf( soundFiles[numSounds++], MAX_QPATH, "%s", token );
	}

	if ( !numSounds ) {
		CG_Printf( S_COLOR_RED "WARNING: no sound files found\n" );
		return;
	}

	// load and parse sound files
	for ( i = 0; i < numSounds; i++ )
	{
		Com_sprintf( filename, sizeof( filename ), "sound/scripts/%s", soundFiles[i] );
		CG_Printf( "...loading '%s'\n", filename );
		len = trap_FS_FOpenFile( filename, &f, FS_READ );
		if ( len <= 0 ) {
			CG_Error( "Couldn't load %s", filename );
		}
		if ( len > MAX_BUFFER ) {
			CG_Error( "%s is too big, make it smaller (max = %i bytes)\n", filename, MAX_BUFFER );
		}
		memset( buffer, 0, sizeof( buffer ) );
		trap_FS_Read( buffer, len, f );
		trap_FS_FCloseFile( f );
		CG_SoundParseSounds( filename, buffer );
	}
}

/*
==============
CG_SoundInit
==============
*/
void CG_SoundInit( void ) {

	if ( numSoundScripts ) {
		// keep all the information, just reset the vars
		int i;

		for ( i = 0; i < numSoundScriptSounds; i++ ) {
			soundScriptSounds[i].lastPlayed = 0;
			soundScriptSounds[i].sfxHandle = 0;
		}
	} else {
		CG_Printf(  "\n.........................\n"
					"Initializing Sound Scripts\n" );
		CG_SoundLoadSoundFiles();
		CG_Printf(  "done.\n" );
	}

}

/*
===========================================================================
Japanese subtitles (from higesho's subtitle table, converted on the
user's PC by convert_jp.ps1 into text/jpsubtitles.dat inside sp_pak9.pk3;
no translation data is shipped with this engine)

File format (same layout as the original table, strings in UTF-8):
  u32 count
  count records of { u32 hash, u32 offset, u32 duration_ms }
  NUL-terminated subtitle strings (lines separated by '\n')
hash is FNV-1a 32 over the sound name, lowercased, '\\' -> '/'.
Records are sorted by hash.
===========================================================================
*/

#define JP_SUB_MAX_DATA   ( 256 * 1024 )
#define JP_SUB_MAX_SFX    4096

static byte jpSubData[JP_SUB_MAX_DATA];
static int jpSubCount = 0;
static qboolean jpSubLoaded = qfalse;
static unsigned int jpSubSfxHash[JP_SUB_MAX_SFX];
static char jpSubSfxName[JP_SUB_MAX_SFX][64];
static char jpSubLastName[128] = "(none)";
static int jpSubLastHit = 0;
static int jpSubLookups = 0;
static int jpSubHits = 0;

static const char *jpSubText = NULL;
static int jpSubStartMs = 0;
static int jpSubDurationMs = 0;
static unsigned int jpSubCurrentHash = 0;

static unsigned int CG_JPSubRead32( const byte *p ) {
	return (unsigned int)p[0] | ( (unsigned int)p[1] << 8 ) |
	       ( (unsigned int)p[2] << 16 ) | ( (unsigned int)p[3] << 24 );
}

static unsigned int CG_JPSubHash( const char *name ) {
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

static void CG_JPSubLoad( void ) {
	fileHandle_t f;
	int len, i;

	jpSubLoaded = qtrue;
	jpSubCount = 0;

	len = trap_FS_FOpenFile( "text/jpsubtitles.dat", &f, FS_READ );
	if ( len <= 4 || len > JP_SUB_MAX_DATA ) {
		if ( len > 0 ) {
			trap_FS_FCloseFile( f );
		}
		return;
	}
	trap_FS_Read( jpSubData, len, f );
	trap_FS_FCloseFile( f );

	jpSubCount = (int)CG_JPSubRead32( jpSubData );
	if ( jpSubCount <= 0 || 4 + jpSubCount * 12 > len ) {
		jpSubCount = 0;
		return;
	}
	/* validate offsets */
	for ( i = 0; i < jpSubCount; i++ ) {
		const byte *rec = jpSubData + 4 + i * 12;
		unsigned int off = CG_JPSubRead32( rec + 4 );
		if ( off >= (unsigned int)len ) {
			jpSubCount = 0;
			return;
		}
	}
}

static qboolean CG_JPSubLookup( unsigned int hash ) {
	int lo, hi;

	if ( !jpSubLoaded ) {
		CG_JPSubLoad();
	}
	if ( !jpSubCount ) {
		return qfalse;
	}
	lo = 0;
	hi = jpSubCount - 1;
	while ( lo <= hi ) {
		int mid = ( lo + hi ) / 2;
		const byte *rec = jpSubData + 4 + mid * 12;
		unsigned int h = CG_JPSubRead32( rec );
		if ( h == hash ) {
			int now = trap_Milliseconds();
			/* ignore immediate retrigger of the same line */
			if ( hash == jpSubCurrentHash && jpSubText &&
			     now - jpSubStartMs < 500 ) {
				return qtrue;
			}
			jpSubText = (const char *)( jpSubData + CG_JPSubRead32( rec + 4 ) );
			jpSubDurationMs = (int)CG_JPSubRead32( rec + 8 );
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

/* try the name as-is, then common variants, in case the registered
   name differs from the name the table was built with */
static void CG_JPSubLookupName( const char *name ) {
	char buf[MAX_QPATH];
	int len;

	if ( !name || !name[0] || !cg_jpSubtitles.integer ) {
		return;
	}
	if ( CG_JPSubLookup( CG_JPSubHash( name ) ) ) {
		return;
	}
	len = strlen( name );
	if ( len > 4 && !Q_stricmp( name + len - 4, ".wav" ) ) {
		Q_strncpyz( buf, name, sizeof( buf ) );
		buf[len - 4] = '\0';
		if ( CG_JPSubLookup( CG_JPSubHash( buf ) ) ) {
			return;
		}
	} else if ( len + 5 < (int)sizeof( buf ) ) {
		Com_sprintf( buf, sizeof( buf ), "%s.wav", name );
		if ( CG_JPSubLookup( CG_JPSubHash( buf ) ) ) {
			return;
		}
	}
	if ( !Q_stricmpn( name, "sound/", 6 ) ) {
		if ( CG_JPSubLookup( CG_JPSubHash( name + 6 ) ) ) {
			return;
		}
		/* sound/xxx without .wav, and with .wav */
		Q_strncpyz( buf, name + 6, sizeof( buf ) );
		len = strlen( buf );
		if ( len > 4 && !Q_stricmp( buf + len - 4, ".wav" ) ) {
			buf[len - 4] = '\0';
			if ( CG_JPSubLookup( CG_JPSubHash( buf ) ) ) {
				return;
			}
		} else if ( len + 5 < (int)sizeof( buf ) ) {
			Com_sprintf( buf, sizeof( buf ), "%s.wav", name + 6 );
			if ( CG_JPSubLookup( CG_JPSubHash( buf ) ) ) {
				return;
			}
		}
	} else {
		/* try adding sound/ prefix, with and without .wav */
		Com_sprintf( buf, sizeof( buf ), "sound/%s", name );
		if ( CG_JPSubLookup( CG_JPSubHash( buf ) ) ) {
			return;
		}
		len = strlen( buf );
		if ( len > 4 && !Q_stricmp( buf + len - 4, ".wav" ) ) {
			buf[len - 4] = '\0';
			if ( CG_JPSubLookup( CG_JPSubHash( buf ) ) ) {
				return;
			}
		} else if ( len + 5 < (int)sizeof( buf ) ) {
			Com_sprintf( buf, sizeof( buf ), "sound/%s.wav", name );
			if ( CG_JPSubLookup( CG_JPSubHash( buf ) ) ) {
				return;
			}
		}
	}
	/* basename only */
	{
		const char *base = strrchr( name, '/' );
		if ( base && base[1] ) {
			if ( CG_JPSubLookup( CG_JPSubHash( base + 1 ) ) ) {
				return;
			}
			Q_strncpyz( buf, base + 1, sizeof( buf ) );
			len = strlen( buf );
			if ( len > 4 && !Q_stricmp( buf + len - 4, ".wav" ) ) {
				buf[len - 4] = '\0';
				CG_JPSubLookup( CG_JPSubHash( buf ) );
			}
		}
	}
}

void CG_JPSubtitle_OnRegisterSound( int handle, const char *name ) {
	if ( handle > 0 && handle < JP_SUB_MAX_SFX && name ) {
		jpSubSfxHash[handle] = CG_JPSubHash( name );
		Q_strncpyz( jpSubSfxName[handle], name, sizeof( jpSubSfxName[handle] ) );
	}
}

void CG_JPSubtitle_OnStartSound( int handle ) {
	const char *before;
	if ( !cg_jpSubtitles.integer ) {
		return;
	}
	if ( handle > 0 && handle < JP_SUB_MAX_SFX && jpSubSfxName[handle][0] ) {
		before = jpSubText;
		jpSubLookups++;
		Q_strncpyz( jpSubLastName, jpSubSfxName[handle], sizeof( jpSubLastName ) );
		CG_JPSubLookupName( jpSubSfxName[handle] );
		jpSubLastHit = ( jpSubText && jpSubText != before ) ||
		               ( jpSubText && trap_Milliseconds() - jpSubStartMs < 100 );
		if ( jpSubLastHit ) {
			jpSubHits++;
		}
	} else if ( handle > 0 && handle < JP_SUB_MAX_SFX && jpSubSfxHash[handle] ) {
		CG_JPSubLookup( jpSubSfxHash[handle] );
	}
}

void CG_JPSubtitle_OnStartStreaming( const char *name ) {
	const char *before = jpSubText;
	if ( name && name[0] ) {
		jpSubLookups++;
		Q_strncpyz( jpSubLastName, name, sizeof( jpSubLastName ) );
	}
	CG_JPSubLookupName( name );
	jpSubLastHit = ( jpSubText && jpSubText != before );
	if ( jpSubLastHit ) {
		jpSubHits++;
	}
}

void CG_JPSubtitle_Draw( void ) {
	return; /* exe-side subtitle draw (cl_scrn.c) handles all states incl. cinematic */
	int now, elapsed, totalLines, showLines, i;
	const char *s;
	float scale, lineHeight, y;
	vec4_t color = { 1.0f, 1.0f, 1.0f, 1.0f };

	if ( !jpSubLoaded ) {
		CG_JPSubLoad();
	}
	if ( cg_jpSubDebug.integer ) {
		char dbg[256];
		vec4_t dbgColor = { 1.0f, 1.0f, 0.0f, 1.0f };
		vec4_t dbgBg = { 0.0f, 0.0f, 0.0f, 0.7f };
		Com_sprintf( dbg, sizeof( dbg ),
			"JPSub count=%i lookups=%i hits=%i lastHit=%i cam=%i last=%s",
			jpSubCount, jpSubLookups, jpSubHits, jpSubLastHit,
			cg.cameraMode, jpSubLastName );
		CG_SetScreenPlacement( PLACE_LEFT, PLACE_TOP );
		CG_FillRect( 0, 0, 640, 26, dbgBg );
		CG_Text_Paint( 8, 20, 0, 0.22f, dbgColor, dbg, 0, 0,
		               ITEM_TEXTSTYLE_SHADOWEDMORE );
		CG_SetScreenPlacement( PLACE_CENTER, PLACE_CENTER );
	}
	if ( !jpSubText || !cg_jpSubtitles.integer ) {
		return;
	}
	now = trap_Milliseconds();
	elapsed = now - jpSubStartMs;
	if ( elapsed < 0 || elapsed > jpSubDurationMs + 400 ) {
		jpSubText = NULL;
		jpSubCurrentHash = 0;
		return;
	}

	/* count lines; reveal them progressively over the duration,
	   weighted by line length (same idea as the original patch) */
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

	scale = 0.32f;
	/* shrink to fit the widest line */
	s = jpSubText;
	for ( i = 0; i < showLines; i++ ) {
		char line[512];
		int l = 0, w;
		while ( s[l] && s[l] != '\n' && l < (int)sizeof( line ) - 1 ) {
			line[l] = s[l];
			l++;
		}
		line[l] = '\0';
		w = CG_Text_Width( line, 0, scale, 0 );
		if ( w > 600 ) {
			scale *= 600.0f / w;
		}
		s += l;
		if ( *s == '\n' ) {
			s++;
		}
	}
	lineHeight = CG_Text_Width( "\xe3\x81\x82", 0, scale, 0 ) * 1.3f;
	if ( lineHeight < 10 ) {
		lineHeight = 10;
	}

	CG_SetScreenPlacement( PLACE_CENTER,
		cg_fixedAspect.integer ? PLACE_BOTTOM : PLACE_CENTER );
	y = 462 - showLines * lineHeight;
	s = jpSubText;
	for ( i = 0; i < showLines; i++ ) {
		char line[512];
		int l = 0, w;
		while ( s[l] && s[l] != '\n' && l < (int)sizeof( line ) - 1 ) {
			line[l] = s[l];
			l++;
		}
		line[l] = '\0';
		w = CG_Text_Width( line, 0, scale, 0 );
		CG_Text_Paint( ( SCREEN_WIDTH - w ) / 2, y + lineHeight, 0, scale,
		               color, line, 0, 0, ITEM_TEXTSTYLE_SHADOWEDMORE );
		y += lineHeight;
		s += l;
		if ( *s == '\n' ) {
			s++;
		}
	}
	CG_SetScreenPlacement( PLACE_CENTER, PLACE_CENTER );
}
