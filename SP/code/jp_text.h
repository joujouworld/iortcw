// UTF-8 Japanese text support: glyph atlas in jpfont/p0 (see zzjp_utf8.pk3)
#include "../jp_chars.h"

static int JP_DecodeUtf8( const char *s, int *bytes ) {
	const unsigned char *u = (const unsigned char *)s;
	if ( u[0] >= 0xE0 && u[0] < 0xF0 && ( u[1] & 0xC0 ) == 0x80 && ( u[2] & 0xC0 ) == 0x80 ) {
		*bytes = 3;
		return ( ( u[0] & 0x0F ) << 12 ) | ( ( u[1] & 0x3F ) << 6 ) | ( u[2] & 0x3F );
	}
	if ( u[0] >= 0xC0 && u[0] < 0xE0 && ( u[1] & 0xC0 ) == 0x80 ) {
		*bytes = 2;
		return ( ( u[0] & 0x1F ) << 6 ) | ( u[1] & 0x3F );
	}
	*bytes = 1;
	return u[0];
}

static int JP_GlyphIndex( int codepoint ) {
	int lo = 0, hi = JP_CHAR_COUNT - 1;
	while ( lo <= hi ) {
		int mid = ( lo + hi ) / 2;
		if ( jpCodepoints[mid] == codepoint ) {
			return mid;
		} else if ( jpCodepoints[mid] < codepoint ) {
			lo = mid + 1;
		} else {
			hi = mid - 1;
		}
	}
	return -1;
}
