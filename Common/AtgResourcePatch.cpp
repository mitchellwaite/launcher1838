HRESULT PackedResource::Create( const CHAR* strFilename )
{
    // Open the file
    DWORD dwNumBytesRead;
	BOOL isEmbedded = FALSE;
	PBYTE pbData = NULL;
	DWORD dwSectSz = 0;
	HANDLE hFile = INVALID_HANDLE_VALUE;

	if(strncmp(strFilename, "embed:\\", strlen("embed:\\")) == 0)
		isEmbedded = TRUE;

	if(isEmbedded)
	{
		HMODULE hmHand = GetModuleHandle(NULL);
		if(hmHand == NULL)
		{
			ATG_PrintError( "File <%s> not found, could not get module handle\n", strFilename );
			return E_FAIL;
		}
		if(!XGetModuleSection(hmHand, &strFilename[7], (PVOID*)&pbData, &dwSectSz))
		{
			ATG_PrintError( "Embedded file <%s> not found\n", &strFilename[7] );
			return E_FAIL;
		}
	}
	else
	{
		hFile = CreateFile( strFilename, GENERIC_READ, FILE_SHARE_READ, NULL,
			OPEN_EXISTING, FILE_ATTRIBUTE_READONLY, NULL );
		if( hFile == INVALID_HANDLE_VALUE )
		{
			ATG_PrintError( "File <%s> not found\n", strFilename );
			return E_FAIL;
		}
	}

    // Read in and verify the XPR magic header
    XPR_HEADER xprh;
	if(isEmbedded)
	{
		memcpy(&xprh, pbData, sizeof(XPR_HEADER));
	}
	else
	{
		if( !ReadFile( hFile, &xprh, sizeof( XPR_HEADER ), &dwNumBytesRead, NULL ) )
		{
			ATG_PrintError( "Error reading XPR header in file <%s>\n", strFilename );
			CloseHandle( hFile );
			return E_FAIL;
		}
	}
    
    if( xprh.dwMagic != XPR2_MAGIC_VALUE )
    {
        ATG_PrintError( "Invalid Xbox Packed Resource (.xpr) file: Magic = 0x%08lx\n", xprh.dwMagic );
        CloseHandle( hFile );
        return E_FAIL;
    }

    // Compute memory requirements
    m_dwSysMemDataSize = xprh.dwHeaderSize;
    m_dwVidMemDataSize = xprh.dwDataSize;

    // Allocate memory
    m_pSysMemData = new BYTE[m_dwSysMemDataSize];
    m_pVidMemData = (BYTE*)AllocateContiguousMemory( m_dwVidMemDataSize, XALLOC_PHYSICAL_ALIGNMENT_4K );

	if(isEmbedded)
	{
		DWORD offset = sizeof(XPR_HEADER);
		memcpy(m_pSysMemData, &pbData[offset], m_dwSysMemDataSize);
		offset += m_dwSysMemDataSize;
		memcpy(m_pVidMemData, &pbData[offset], m_dwVidMemDataSize);
	}
	else
	{
		// Read in the data from the file
		ReadFile( hFile, m_pSysMemData, m_dwSysMemDataSize, &dwNumBytesRead, NULL );
		ReadFile( hFile, m_pVidMemData, m_dwVidMemDataSize, &dwNumBytesRead, NULL );

		// Done with the file
		CloseHandle( hFile );
	}

    // Extract resource table from the header data
    m_dwNumResourceTags = *(DWORD*)(m_pSysMemData+0);
    m_pResourceTags     = (RESOURCE*)(m_pSysMemData+4);

    // Patch up the resources
    for( DWORD i=0; i<m_dwNumResourceTags; i++ )
    {
        m_pResourceTags[i].strName = (CHAR*)( m_pSysMemData + (DWORD)m_pResourceTags[i].strName );

        // Fixup the texture memory
        if( (m_pResourceTags[i].dwType & 0xffff0000) == (RESOURCETYPE_TEXTURE & 0xffff0000) )
        {
            D3DTexture* pTexture = (D3DTexture*)&m_pSysMemData[m_pResourceTags[i].dwOffset];
    
            // Adjust Base address according to where memory was allocated
            XGOffsetBaseTextureAddress( pTexture, m_pVidMemData, m_pVidMemData );
        }
    }

    return S_OK;
}