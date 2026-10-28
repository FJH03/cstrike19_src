#ifndef CSGO2019_INVENTORY_NAME_CODEC_H
#define CSGO2019_INVENTORY_NAME_CODEC_H

#include <stddef.h>

// The wire format is one ASCII token. Never put an inventory name directly in
// a console command: quotes, spaces and separators are valid name characters.
inline bool InventoryNameValidUTF8( const char *text, size_t length,
	size_t maximumBytes=160, size_t maximumCharacters=160 )
{
	if ( !text || length>maximumBytes ) return false;
	size_t characters=0;
	for ( size_t i=0; i<length; )
	{
		const unsigned char first=static_cast<unsigned char>(text[i++]);
		unsigned int codepoint=first, minimum=0;
		size_t continuation=0;
		if ( first>=0xc2 && first<=0xdf ) { codepoint=first&0x1f; continuation=1; minimum=0x80; }
		else if ( first>=0xe0 && first<=0xef ) { codepoint=first&0x0f; continuation=2; minimum=0x800; }
		else if ( first>=0xf0 && first<=0xf4 ) { codepoint=first&7; continuation=3; minimum=0x10000; }
		else if ( first>=0x80 ) return false;
		if ( continuation>length-i ) return false;
		for ( size_t j=0; j<continuation; ++j )
		{
			const unsigned char next=static_cast<unsigned char>(text[i++]);
			if ( (next&0xc0)!=0x80 ) return false;
			codepoint=(codepoint<<6)|(next&0x3f);
		}
		if ( codepoint<minimum || codepoint>0x10ffff || (codepoint>=0xd800 && codepoint<=0xdfff)
			|| codepoint<0x20 || (codepoint>=0x7f && codepoint<=0x9f) || ++characters>maximumCharacters ) return false;
	}
	return true;
}

inline bool InventoryNameEncodeHex( const char *text, size_t length, char *output, size_t outputSize )
{
	if ( !output || !outputSize ) return false;
	output[0]=0;
	if ( !InventoryNameValidUTF8(text,length) || outputSize<(length ? length*2+1 : 2) ) return false;
	if ( !length ) { output[0]='-'; output[1]=0; return true; }
	const char digits[]="0123456789abcdef";
	for ( size_t i=0; i<length; ++i )
	{
		const unsigned char value=static_cast<unsigned char>(text[i]);
		output[2*i]=digits[value>>4]; output[2*i+1]=digits[value&15];
	}
	output[length*2]=0;
	return true;
}

inline int InventoryNameHexDigit( char value )
{
	return value>='0' && value<='9' ? value-'0' : value>='a' && value<='f' ? value-'a'+10
		: value>='A' && value<='F' ? value-'A'+10 : -1;
}

inline bool InventoryNameDecodeHex( const char *hex, char *output, size_t outputSize )
{
	if ( !output || !outputSize ) return false;
	output[0]=0;
	if ( !hex || !*hex ) return false;
	if ( hex[0]=='-' && !hex[1] ) return true;
	size_t length=0;
	while ( hex[length] ) { if ( length>=320 ) return false; ++length; }
	if ( length%2 || outputSize<=length/2 ) return false;
	// Decode into a temporary buffer so malformed input cannot leave a prefix.
	char decoded[161];
	for ( size_t i=0; i<length/2; ++i )
	{
		const int high=InventoryNameHexDigit(hex[2*i]), low=InventoryNameHexDigit(hex[2*i+1]);
		if ( high<0 || low<0 ) return false;
		decoded[i]=char((high<<4)|low);
	}
	if ( !InventoryNameValidUTF8(decoded,length/2) ) return false;
	for ( size_t i=0; i<length/2; ++i ) output[i]=decoded[i];
	output[length/2]=0;
	return true;
}

#endif
