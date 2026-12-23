///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
// Copyright © 1999-2026  Washington State Department of Transportation
//                        Bridge and Structures Office
//
// This program is free software; you can redistribute it and/or modify
// it under the terms of the Alternate Route Open Source License as 
// published by the Washington State Department of Transportation, 
// Bridge and Structures Office.
//
// This program is distributed in the hope that it will be useful, but 
// distribution is AS IS, WITHOUT ANY WARRANTY; without even the implied 
// warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See 
// the Alternate Route Open Source License for more details.
//
// You should have received a copy of the Alternate Route Open Source 
// License along with this program; if not, write to the Washington 
// State Department of Transportation, Bridge and Structures Office, 
// P.O. Box  47340, Olympia, WA 98503, USA or e-mail 
// Bridge_Support@wsdot.wa.gov
///////////////////////////////////////////////////////////////////////
#include <PgsExt\PgsExtLib.h>
#include <PgsExt\CatalogServers.h>
#include "intsafe.h" // for SHORT_MAX

CCatalogServers::CCatalogServers()
{
}

CCatalogServers::~CCatalogServers()
{
   m_Servers.clear();
}

void CCatalogServers::SetAppName(LPCTSTR strAppName)
{
   m_AppName = strAppName;
}

LPCTSTR CCatalogServers::GetAppName() const
{
   ATLASSERT(!m_AppName.IsEmpty()); // did you forget to call SetAppName
   return m_AppName;
}

void CCatalogServers::SetTemplateFileExtenstion(LPCTSTR strExt)
{
   m_strExt = strExt;
}

void CCatalogServers::AddServer(CCatalogServer* server)
{
	m_Servers.insert( ServerPtr(server) );
}

IndexType CCatalogServers::GetServerCount() const
{
   return m_Servers.size();
}

const CCatalogServer* CCatalogServers::GetServer(IndexType index) const
{
   Servers::const_iterator iter = m_Servers.begin();
   for ( IndexType i = 0; i < index; i++ )
      iter++;

   return iter->get();
}

const CCatalogServer* CCatalogServers::GetServer(LPCTSTR strName) const
{
   ServerPtr target(new CHttpCatalogServer(m_AppName,strName,CString("bogus"),m_strExt));
   Servers::const_iterator found = m_Servers.find( target );

   if(found == m_Servers.end())
   {
      ATLASSERT(false);
      return nullptr;
   }
   else
   {
      return ( found == m_Servers.end() ? m_Servers.begin()->get() : found->get() );
   }
}

void CCatalogServers::RemoveServer(IndexType index)
{
   Servers::iterator iter = m_Servers.begin();
   for ( IndexType i = 0; i < index; i++ )
      iter++;

   m_Servers.erase(iter);
}

void CCatalogServers::RemoveServer(LPCTSTR strName)
{
   ServerPtr target(new CHttpCatalogServer(m_AppName,strName,CString("bogus"),m_strExt));
   Servers::iterator found = m_Servers.find(target);
   if (found != m_Servers.end())
   {
      m_Servers.erase(found);
   }
}

bool CCatalogServers::IsServerDefined(LPCTSTR strName) const
{
   ServerPtr target(new CHttpCatalogServer(m_AppName,strName,CString("bogus"),m_strExt));
   Servers::const_iterator found = m_Servers.find(target);
   return ( found == m_Servers.end() ? false : true );
}

void CCatalogServers::LoadFromRegistry(CWinApp* theApp)
{
   m_Servers.clear();
   m_MovedServers.clear();
   m_RegistryNames.clear();

   HKEY hAppKey = theApp->GetAppRegistryKey();
   HKEY hSecKey;
   if ( ::RegOpenKey(hAppKey,_T("Servers"),&hSecKey) == ERROR_SUCCESS )
   {
      // Load in old format
      int count = theApp->GetProfileInt(_T("Servers"),_T("Count"),-1);
      if ( count > 0 )
      {
         for ( int i = 0; i < count; i++ )
         {
            CString key(TCHAR(i+_T('A')));
            CString strValue = theApp->GetProfileString(_T("Servers"),key);

            CCatalogServer* pserver = CreateCatalogServer(m_AppName,strValue,m_strExt);

            if (pserver!=nullptr) // this is not good, but an assert should fire in CreateCatalogServer to help debugging
            {
               m_Servers.insert( ServerPtr(pserver) );
            }
         }
      }

      // Delete the "Servers" section from the registry (no longer using it)
      ::RegCloseKey(hSecKey);

      SaveToRegistry(theApp); // save in new format

      // delete the old key
      ::RegDeleteKey(hAppKey,_T("Servers"));
   }
   else
   {
      hSecKey = theApp->GetSectionKey(_T("CatalogServers"));
      if ( hSecKey )
      {
         DWORD dwIndex = 0;
         TCHAR serverName[SHORT_MAX];
         TCHAR serverString[SHORT_MAX];
         DWORD serverNameSize = _countof(serverName); // characters
         DWORD serverStringSize = sizeof(serverString); // bytes
         DWORD type;
         // Stop on any error, not only ERROR_NO_MORE_ITEMS. If another instance of the program saves its servers while
         // this one is reading, the key is deleted and every call after that fails (ERROR_KEY_DELETED)
         while ( ::RegEnumValue(hSecKey,dwIndex++,&serverName[0],&serverNameSize,nullptr,&type,(LPBYTE)&serverString[0],&serverStringSize) == ERROR_SUCCESS )
         {
            CCatalogServer* pServer = CreateCatalogServer(m_AppName,serverName,serverString,m_strExt );
            if ( pServer )
            {
               m_Servers.insert( ServerPtr(pServer) );
               m_RegistryNames.insert(serverName); // a setting that can't be read is left alone when the servers are saved
            }

            serverNameSize = _countof(serverName);
            serverStringSize = sizeof(serverString);
         };

         ::RegCloseKey(hSecKey);
      }
   }

   ::RegCloseKey(hAppKey);

   // The WSDOT configurations moved from the WSDOT FTP site to the WSDOT web site.
   // Point any server that still uses an old WSDOT address at the new one, keeping its name,
   // so the selected server and configuration don't change. The old address stays in the
   // registry (see SaveToRegistry) for earlier program versions, which can't read the new server.
   std::vector<std::pair<CString, CString>> legacyServers; // name, settings string
   for (const auto& server : m_Servers)
   {
      const CManifestCatalogServer* pServer = dynamic_cast<const CManifestCatalogServer*>(server.get());
      if (pServer && IsLegacyWSDOTAddress(pServer->GetAddress()))
      {
         legacyServers.emplace_back(pServer->GetServerName(), GetCreationString(pServer));
      }
   }

   for (const auto& legacy : legacyServers)
   {
      RemoveServer(legacy.first);
      CCatalogServer* pServer = new CHttpCatalogServer(m_AppName,legacy.first,GetWSDOTConfigurationServerAddress(),m_strExt);
      m_Servers.insert( ServerPtr(pServer) );
      m_MovedServers[legacy.first] = std::make_pair(legacy.second, GetCreationString(pServer));
   }

   // Always have a WSDOT and TxDOT server
   if (!IsServerDefined(_T("WSDOT")) && m_AppName != _T("TOGA")) // don't need a wsdot toga server
   {
      m_Servers.insert( ServerPtr(new CHttpCatalogServer(m_AppName,m_strExt)) ); // wsdot
   }

   if (!IsServerDefined(_T("TxDOT")) && m_AppName != _T("PGSplice")) // TxDOT does not have a PGSplice server
   {
      CString url = CString("https://ftp.dot.state.tx.us/pub/txdot-info/brg/") + CString(m_AppName).MakeLower() + CString("/");
      m_Servers.insert( ServerPtr( new CHttpCatalogServer(m_AppName,CString("TxDOT"),url,m_strExt) ) );
   }
}

void CCatalogServers::SaveToRegistry(CWinApp* theApp) const
{
   // The servers are updated in place. Another instance of the program can read them at any time, so they can't be
   // deleted and written again. Only the servers that were removed from this list are deleted. Servers that
   // another instance added since this list was loaded are left alone.
   if (HKEY hSecKey = theApp->GetSectionKey(_T("CatalogServers")))
   {
      for (const auto& name : m_RegistryNames)
      {
         if (!IsServerDefined(name))
         {
            ::RegDeleteValue(hSecKey, name);
         }
      }
      ::RegCloseKey(hSecKey);
   }
   m_RegistryNames.clear();

   // Save current servers
   Servers::const_iterator iter;
   for ( iter = m_Servers.begin(); iter != m_Servers.end(); iter++ )
   {
      const CCatalogServer* pServer = iter->get();
      CString server_creation_string = GetCreationString(pServer);

      CString key(pServer->GetServerName());

      // A server moved from an old WSDOT address keeps its old address in the registry, unless it was changed
      auto moved = m_MovedServers.find(key);
      if (moved != m_MovedServers.end() && moved->second.second == server_creation_string)
      {
         server_creation_string = moved->second.first;
      }

      theApp->WriteProfileString(_T("CatalogServers"), key, server_creation_string);
      m_RegistryNames.insert(key);
   }
}
