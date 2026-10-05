//=================================================================================================
//
//  Minimal AES subset of OpenSSL 1.0.1e (libeay32) for the x64 port.
//
//  panorama_text_pango only needs AES_set_decrypt_key + AES_decrypt (single-block ECB decrypt
//  used by steamextra/common/uifontfile.cpp).  Instead of building a 23 MB OpenSSL we implement
//  those two entry points on top of Windows CNG (bcrypt.dll, loaded dynamically so the caller
//  needs no extra import library).
//
//  The AES_KEY layout matches external/openssl-1.0.1e/steaminc/openssl/aes.h
//  (unsigned int rd_key[60]; int rounds;).  We store the raw key bytes in rd_key and the key
//  length in rounds, and only ever pass the struct back to ourselves.
//
//=================================================================================================

#include <windows.h>
#include <string.h>

typedef struct aes_key_st
{
	unsigned int rd_key[60];
	int rounds;
} AES_KEY;

typedef LONG NTSTATUS;

typedef NTSTATUS (WINAPI *PFN_BCryptOpenAlgorithmProvider)( void **phAlgorithm, LPCWSTR pszAlgId, LPCWSTR pszImplementation, ULONG dwFlags );
typedef NTSTATUS (WINAPI *PFN_BCryptSetProperty)( void *hObject, LPCWSTR pszProperty, PUCHAR pbInput, ULONG cbInput, ULONG dwFlags );
typedef NTSTATUS (WINAPI *PFN_BCryptGenerateSymmetricKey)( void *hAlgorithm, void **phKey, PUCHAR pbKeyObject, ULONG cbKeyObject, PUCHAR pbSecret, ULONG cbSecret, ULONG dwFlags );
typedef NTSTATUS (WINAPI *PFN_BCryptDecrypt)( void *hKey, PUCHAR pbInput, ULONG cbInput, void *pPaddingInfo, PUCHAR pbIV, ULONG cbIV, PUCHAR pbOutput, ULONG cbOutput, ULONG *pcbResult, ULONG dwFlags );
typedef NTSTATUS (WINAPI *PFN_BCryptDestroyKey)( void *hKey );
typedef NTSTATUS (WINAPI *PFN_BCryptCloseAlgorithmProvider)( void *hAlgorithm, ULONG dwFlags );

static HMODULE s_hBCrypt;
static PFN_BCryptOpenAlgorithmProvider		pOpenAlgorithm;
static PFN_BCryptSetProperty				pSetProperty;
static PFN_BCryptGenerateSymmetricKey		pGenerateKey;
static PFN_BCryptDecrypt					pDecrypt;
static PFN_BCryptDestroyKey					pDestroyKey;
static PFN_BCryptCloseAlgorithmProvider		pCloseAlgorithm;

static void		*s_hAlg;
static void		*s_hKey;			// cached BCRYPT_KEY_HANDLE for the last used key
static unsigned char s_lastKey[32];
static int		s_lastKeyLen;

#define NT_SUCCESS(x) ((x) >= 0)

static int EnsureBCrypt( void )
{
	if ( s_hBCrypt )
		return pDecrypt != NULL;

	s_hBCrypt = LoadLibraryW( L"bcrypt.dll" );
	if ( !s_hBCrypt )
		return 0;

	pOpenAlgorithm	= (PFN_BCryptOpenAlgorithmProvider)GetProcAddress( s_hBCrypt, "BCryptOpenAlgorithmProvider" );
	pSetProperty	= (PFN_BCryptSetProperty)GetProcAddress( s_hBCrypt, "BCryptSetProperty" );
	pGenerateKey	= (PFN_BCryptGenerateSymmetricKey)GetProcAddress( s_hBCrypt, "BCryptGenerateSymmetricKey" );
	pDecrypt		= (PFN_BCryptDecrypt)GetProcAddress( s_hBCrypt, "BCryptDecrypt" );
	pDestroyKey		= (PFN_BCryptDestroyKey)GetProcAddress( s_hBCrypt, "BCryptDestroyKey" );
	pCloseAlgorithm	= (PFN_BCryptCloseAlgorithmProvider)GetProcAddress( s_hBCrypt, "BCryptCloseAlgorithmProvider" );

	return pOpenAlgorithm && pSetProperty && pGenerateKey && pDecrypt && pDestroyKey && pCloseAlgorithm;
}

static void DestroyCachedKey( void )
{
	if ( s_hKey && pDestroyKey )
		pDestroyKey( s_hKey );
	s_hKey = NULL;
	s_lastKeyLen = 0;
}

static int CreateCachedKey( const unsigned char *pKey, int nKeyLen )
{
	if ( !s_hAlg )
	{
		if ( !NT_SUCCESS( pOpenAlgorithm( &s_hAlg, L"AES", NULL, 0 ) ) )
			return 0;
		if ( !NT_SUCCESS( pSetProperty( s_hAlg, L"ChainingMode", (PUCHAR)L"ChainingModeECB", sizeof( L"ChainingModeECB" ), 0 ) ) )
		{
			pCloseAlgorithm( s_hAlg, 0 );
			s_hAlg = NULL;
			return 0;
		}
	}

	if ( !NT_SUCCESS( pGenerateKey( s_hAlg, &s_hKey, NULL, 0, (PUCHAR)pKey, (ULONG)nKeyLen, 0 ) ) )
		return 0;

	memcpy( s_lastKey, pKey, nKeyLen );
	s_lastKeyLen = nKeyLen;
	return 1;
}

//-------------------------------------------------------------------------------------------------

int AES_set_decrypt_key( const unsigned char *userKey, const int bits, AES_KEY *key )
{
	if ( !userKey || !key || bits <= 0 || bits > 256 || ( bits & 7 ) != 0 )
		return -1;

	key->rounds = bits / 8;
	memset( key->rd_key, 0, sizeof( key->rd_key ) );
	memcpy( key->rd_key, userKey, (size_t)key->rounds );
	return 0;
}

void AES_decrypt( const unsigned char *in, unsigned char *out, const AES_KEY *key )
{
	ULONG cbResult = 0;
	const unsigned char *pRawKey = (const unsigned char *)key->rd_key;
	int nKeyLen = key->rounds;

	if ( !in || !out || nKeyLen <= 0 || nKeyLen > 32 || !EnsureBCrypt() )
		return;

	if ( !s_hKey || s_lastKeyLen != nKeyLen || memcmp( s_lastKey, pRawKey, (size_t)nKeyLen ) != 0 )
	{
		DestroyCachedKey();
		if ( !CreateCachedKey( pRawKey, nKeyLen ) )
			return;
	}

	pDecrypt( s_hKey, (PUCHAR)in, 16, NULL, NULL, 0, out, 16, &cbResult, 0 );
}
