//====== Copyright © 1996-2006, Valve Corporation, All rights reserved. =======//
//
// Purpose: D3DX command implementation.
//
// $NoKeywords: $
//
//=============================================================================//

#include "shadercompile.h"

#include "d3dxfxc.h"
#include "cmdsink.h"

// Required to compile using D3DX* routines in the same process
#include <d3dx9shader.h>
#include <wincrypt.h>

#include <tier0/icommandline.h>
#include <tier1/strtools.h>

#define D3DXSHADER_MICROCODE_BACKEND_OLD_DEPRECATED ( 1 << 25 )

namespace InterceptFxc
{

	// The command that is intercepted by this namespace routines
	enum ExecutableEnum
	{
		EXEC_FXC,
		EXEC_SCE_CGC,
		EXEC_COUNT
	};
	static const char * g_pExecutables[EXEC_COUNT] = 
	{
		"fxc.exe",
		"sce-cgc.exe"
	};

	namespace Private		 
	{
		// Macros that disappear during preprocessing cannot change the bytecode.
		// Share these results across the local worker processes, including aliases.
		static bool CacheName( LPD3DXBUFFER pSource, const char *pModel, char *pName, size_t nName )
		{
			pName[0] = 0;
			char directory[MAX_PATH];
			if ( !GetEnvironmentVariableA( "CSGO2019_SHADER_CACHE", directory, sizeof( directory ) ) )
				return false;
			HCRYPTPROV provider = 0;
			HCRYPTHASH hash = 0;
			if ( !CryptAcquireContextA( &provider, NULL, NULL, PROV_RSA_AES, CRYPT_VERIFYCONTEXT ) )
				return false;
			bool ok = !!CryptCreateHash( provider, CALG_SHA_256, 0, 0, &hash );
			if ( ok )
			{
				ok = !!CryptHashData( hash, reinterpret_cast<const BYTE *>( "D3DX43-flags0-cache1" ), 20, 0 );
				ok = !!CryptHashData( hash, reinterpret_cast<const BYTE *>( pModel ), V_strlen( pModel ), 0 ) && ok;
				const char *begin = static_cast<const char *>( pSource->GetBufferPointer() );
				const char *end = begin + pSource->GetBufferSize();
				char *normalized = new char[pSource->GetBufferSize()];
				char *write = normalized;
				while ( begin < end )
				{
					const char *next = static_cast<const char *>( memchr( begin, '\n', end - begin ) );
					if ( next ) ++next; else next = end;
					const char *text = begin;
					while ( text < next && ( *text == ' ' || *text == '\t' ) ) ++text;
					// Worker directory names in #line affect diagnostics, not shader semantics.
					if ( !( next - text >= 5 && !memcmp( text, "#line", 5 ) ) )
					{
						memcpy( write, begin, next - begin );
						write += next - begin;
					}
					begin = next;
				}
				ok = !!CryptHashData( hash, reinterpret_cast<const BYTE *>( normalized ), write - normalized, 0 ) && ok;
				delete [] normalized;
				BYTE digest[32]; DWORD size = sizeof( digest );
				ok = !!CryptGetHashParam( hash, HP_HASHVAL, digest, &size, 0 ) && ok;
				if ( ok )
				{
					char hex[65];
					for ( int i = 0; i < 32; ++i ) V_snprintf( hex + 2*i, 3, "%02x", digest[i] );
					V_snprintf( pName, nName, "%s\\%s.bin", directory, hex );
				}
			}
			if ( hash ) CryptDestroyHash( hash );
			CryptReleaseContext( provider, 0 );
			return ok;
		}

		static bool ReadCache( const char *pName, LPD3DXBUFFER *ppShader, HMODULE hCompiler )
		{
			HANDLE file = CreateFileA( pName, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, NULL, OPEN_EXISTING, 0, NULL );
			if ( file == INVALID_HANDLE_VALUE ) return false;
			DWORD size = GetFileSize( file, NULL ), read = 0;
			typedef HRESULT (WINAPI *CreateBufferFn)( DWORD, LPD3DXBUFFER * );
			CreateBufferFn create = reinterpret_cast<CreateBufferFn>( GetProcAddress( hCompiler, "D3DXCreateBuffer" ) );
			bool ok = size >= 8 && size < 1024*1024 && create && SUCCEEDED( create( size, ppShader ) );
			if ( ok ) ok = ReadFile( file, (*ppShader)->GetBufferPointer(), size, &read, NULL ) && read == size;
			CloseHandle( file );
			if ( !ok && *ppShader ) { (*ppShader)->Release(); *ppShader = NULL; }
			return ok;
		}

		static void WriteCache( const char *pName, LPD3DXBUFFER pShader )
		{
			char temporary[MAX_PATH];
			V_snprintf( temporary, sizeof( temporary ), "%s.%lu.tmp", pName, GetCurrentProcessId() );
			HANDLE file = CreateFileA( temporary, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL );
			if ( file == INVALID_HANDLE_VALUE ) return;
			DWORD written = 0;
			bool ok = !!WriteFile( file, pShader->GetBufferPointer(), pShader->GetBufferSize(), &written, NULL );
			CloseHandle( file );
			if ( ok && written == pShader->GetBufferSize() ) MoveFileExA( temporary, pName, MOVEFILE_REPLACE_EXISTING );
			DeleteFileA( temporary );
		}
		//
		// Response implementation
		//
		class CResponse : public CmdSink::IResponse
		{
		public:
			explicit CResponse( LPD3DXBUFFER pShader, LPD3DXBUFFER pListing, HRESULT hr );
			~CResponse( void );

		public:
			virtual bool Succeeded( void ) { return m_pShader && (m_hr == D3D_OK); }
			virtual size_t GetResultBufferLen( void ) { return ( Succeeded() ? m_pShader->GetBufferSize() : 0 ); }
			virtual const void * GetResultBuffer( void ) { return ( Succeeded() ? m_pShader->GetBufferPointer() : NULL ); }
			virtual const char * GetListing( void ) { return (const char *) ( m_pListing ? m_pListing->GetBufferPointer() : NULL ); }

		protected:
			LPD3DXBUFFER m_pShader;
			LPD3DXBUFFER m_pListing;
			HRESULT m_hr;
		};

		CResponse::CResponse( LPD3DXBUFFER pShader, LPD3DXBUFFER pListing, HRESULT hr ) :
			m_pShader(pShader),
			m_pListing(pListing),
			m_hr(hr)
		{
			NULL;
		}

		CResponse::~CResponse( void )
		{
			if ( m_pShader )
				m_pShader->Release();

			if ( m_pListing )
				m_pListing->Release();
		}

		//
		// Perform a fast shader file compilation.
		//		TODO: avoid writing "shader.o" and "output.txt" files to avoid extra filesystem access.
		//
		// @param pszFilename		the filename to compile (e.g. "debugdrawenvmapmask_vs20.fxc")
		// @param pMacros			null-terminated array of macro-defines
		// @param pszModel			shader model for compilation
		//
		void FastShaderCompile( ExecutableEnum nExecutable, const char *pszFilename, const D3DXMACRO *pMacros, const char *pszModel, CmdSink::IResponse **ppResponse )
		{
			LPD3DXBUFFER pShader = NULL; // NOTE: Must release the COM interface later
			LPD3DXBUFFER pErrorMessages = NULL; // NOTE: Must release COM interface later
			
			HRESULT hresult = S_OK;

			// The PC compiler does not need Valve's unavailable dx_proxy backend.
			// Keep the June 2010 compiler used by the shipped legacy shaders.
			typedef HRESULT (WINAPI *CompileFromFileFn)( LPCSTR, const D3DXMACRO *, LPD3DXINCLUDE,
				LPCSTR, LPCSTR, DWORD, LPD3DXBUFFER *, LPD3DXBUFFER *, LPD3DXCONSTANTTABLE * );
			static HMODULE s_hCompiler = LoadLibraryA( "d3dx9_43.dll" );
			static CompileFromFileFn s_pCompile = s_hCompiler ? reinterpret_cast<CompileFromFileFn>(
				GetProcAddress( s_hCompiler, "D3DXCompileShaderFromFileA" ) ) : NULL;
			if ( !s_pCompile )
				Error( "Cannot load d3dx9_43.dll / D3DXCompileShaderFromFileA (Win32 error %lu)\n", GetLastError() );
			char cacheFile[MAX_PATH] = {};
			bool bWasCached = false;
			char cacheDirectory[MAX_PATH];
			if ( GetEnvironmentVariableA( "CSGO2019_SHADER_CACHE", cacheDirectory, sizeof( cacheDirectory ) ) )
			{
				typedef HRESULT (WINAPI *PreprocessFn)( LPCSTR, const D3DXMACRO *, LPD3DXINCLUDE, LPD3DXBUFFER *, LPD3DXBUFFER * );
				PreprocessFn preprocess = reinterpret_cast<PreprocessFn>( GetProcAddress( s_hCompiler, "D3DXPreprocessShaderFromFileA" ) );
				LPD3DXBUFFER source = NULL, errors = NULL;
				if ( preprocess && SUCCEEDED( preprocess( pszFilename, pMacros, NULL, &source, &errors ) ) && source )
				{
					if ( CacheName( source, pszModel, cacheFile, sizeof( cacheFile ) ) && ReadCache( cacheFile, &pShader, s_hCompiler ) )
					{
						hresult = D3D_OK;
						bWasCached = true;
					}
				}
				if ( source ) source->Release();
				if ( errors ) errors->Release();
			}
			if ( !pShader ) hresult = s_pCompile( pszFilename, pMacros, NULL /* LPD3DXINCLUDE */,
				"main",	pszModel, 0, &pShader, &pErrorMessages,
				NULL /* LPD3DXCONSTANTTABLE *ppConstantTable */ );
			if ( pShader && SUCCEEDED( hresult ) && cacheFile[0] && !bWasCached ) WriteCache( cacheFile, pShader );

			if ( ppResponse )
			{
				*ppResponse = new CResponse( pShader, pErrorMessages, hresult );
			}
			else
			{
				if ( pShader )
				{
					pShader->Release();
				}

				if ( pErrorMessages )
				{
					pErrorMessages->Release();
				}
			}
		}

	}; // namespace Private

	// return the next option (starting with -D or /D), or NULL
	inline char * FindOptionD( char * pCommand )
	{
		char * p = pCommand;
		while( V_isspace(*p) )
			++p;
		while( *p )
		{
			if( ( *p == '/' || *p == '-' ) && p[1] == 'D' )
			{
				return p + 2;
			}
			++p;
		}
		return NULL;
	}
	
	

	//
	// Completely mimic the behaviour of "fxc.exe" in the specific cases related
	// to shader compilations.
	//
	// @param pCommand       the command in form
	//		"fxc.exe /DSHADERCOMBO=1 /DTOTALSHADERCOMBOS=4 /DCENTROIDMASK=0 /DNUMDYNAMICCOMBOS=4 /DFLAGS=0x0 /DNUM_BONES=1 /Dmain=main /Emain /Tvs_2_0 /DSHADER_MODEL_VS_2_0=1 /D_X360=1 /nologo /Foshader.o debugdrawenvmapmask_vs20.fxc>output.txt 2>&1"
	//
	void ExecuteCommand( ExecutableEnum nExecutable, const char *pCommand, CmdSink::IResponse **ppResponse )
	{
		// A duplicate portion of memory for modifications
		void *bufEditableCommand = alloca( strlen( pCommand ) + 1 );
		char *pEditableCommand = strcpy( (char *) bufEditableCommand, pCommand );

		// Macros to be defined for D3DX
		CUtlVector<D3DXMACRO> macros;

		// Shader model (determined when parsing "/D" flags)
		const char *pszShaderModel = NULL;

		// Iterate over the command line and find all "/D...=..." settings
		for ( char *pszFlag = pEditableCommand;
			( pszFlag = FindOptionD( pszFlag ) ) != NULL;
			/* advance inside */ )
		{
			// Name is immediately after "/D" or "-D", which is taken care of by FindOptionD
			char *pszFlagName = pszFlag ;
			
			// Value will be determined later
			char *pszValue = "";

			if ( char *pchEq = strchr( pszFlag, '=' ) )
			{
				// Value is after '=' sign
				*pchEq = 0;
				pszValue = pchEq + 1;
				pszFlag = pszValue;
			}

			if ( char *pchSpace = strchr( pszFlag, ' ' ) )
			{
				// Space is designating the end of the flag
				*pchSpace = 0;
				pszFlag = pchSpace + 1;
			}
			else
			{
				// Reached end of command line
				pszFlag = "";
			}

			// Shader model extraction; see src\devtools\bin\fxc_prep.pl for details how this is generated;
			// for PS3, it'll be sce_vp_rsx or sce_fp_rsx
			if ( !strncmp(pszFlagName, "SHADER_MODEL_", 13) )
			{
				pszShaderModel = pszFlagName + 13;
			}

			// Add the macro definition to the macros array
			int iMacroIdx = macros.AddToTail();
			D3DXMACRO &m = macros[iMacroIdx];

			// Fill the macro data
			m.Name = pszFlagName;
			m.Definition = pszValue;
		}

		// Add a NULL-terminator
		{
			D3DXMACRO nullTerminatorMacro = { NULL, NULL };
			macros.AddToTail( nullTerminatorMacro );
		}

		// Convert shader model to lowercase
		char chShaderModel[20] = {0};
		if(pszShaderModel)
		{
			Q_strncpy( chShaderModel, pszShaderModel, sizeof(chShaderModel) - 1 );
		}
		Q_strlower( chShaderModel );

		// Determine the file name (at the end of the command line before redirection)
		char const *pszFilename = "";
		if ( const char *pchCmdRedirect = strstr( pCommand, ">output.txt " ) )
		{
			size_t uCmdEndOffset = ( pchCmdRedirect - pCommand );

			pEditableCommand[uCmdEndOffset] = 0;
			pszFilename = &pEditableCommand[uCmdEndOffset];

			while ( pszFilename > pEditableCommand &&
				pszFilename[-1] &&
				' ' != pszFilename[-1] )
			{
				-- pszFilename;
			}
		}

		// Compile the stuff
		Private::FastShaderCompile( nExecutable, pszFilename, macros.Base(), chShaderModel, ppResponse );
	}

	bool TryExecuteCommand( const char *pCommand, CmdSink::IResponse **ppResponse )
	{
		{
			static bool s_bNoIntercept = ( CommandLine()->FindParm("-nointercept") != 0 );
			if ( !s_bNoIntercept )
			{
				const char * pExecutable = pCommand;
				while( *pExecutable && V_isspace(*pExecutable) )
					++pExecutable;
				const char *pExecutableEnd = pExecutable;
				while( *pExecutableEnd && !V_isspace(*pExecutableEnd) )
					++pExecutableEnd;

				for( int i = 0;i < EXEC_COUNT; ++i )
				{
					if( pExecutable == strstr( pExecutable, g_pExecutables[i] ) )
					{
						
						// Trap "???.exe" so that we did not spawn extra process 
						//Msg( "[shadercompile] Intercepting call to %s\n", g_pExecutables[i] );
						
						const char *pParameters = pExecutableEnd;
						while( *pParameters && V_isspace(*pParameters) )
							++pParameters ;
						
						InterceptFxc::ExecuteCommand( ( ExecutableEnum )i, pParameters, ppResponse );
						return true;
					}
				}
			}
		}

		return false;
	}

}; // namespace InterceptFxc




