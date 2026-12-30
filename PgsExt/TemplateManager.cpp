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
#include "TemplateManager.h"
#include <PgsExt\CatalogServer.h>
#include <PsgLib\PGSExceptions.h>
#include <memory>


CTemplateManager::CTemplateManager(LPCTSTR strExt,CHAR chSep) :
m_strExt(strExt),
m_cFolderSeparator(chSep)
{
}

void CTemplateManager::GetTemplates(const CString& strRootSourcePath,const CString& strRootDestinationPath,IProgressMonitor* pProgress)
{
   // Get files at the root level
   GetTemplateFiles(strRootSourcePath,strRootDestinationPath,pProgress);

   // Drill down into sub folders
   CFileFind* pFinder = CreateFileFinder();
   CString strObject = strRootSourcePath;
   // make sure the path ends with a slash
   if ( strObject.GetAt(strObject.GetLength()-1) != m_cFolderSeparator )
      strObject += CString(m_cFolderSeparator);

   strObject += "*.*";

   BOOL bWorkingOnFolders = pFinder->FindFile(strObject);
   std::vector<std::pair<CString,CString>> folders;
   while ( bWorkingOnFolders )
   {
      bWorkingOnFolders = pFinder->FindNextFile();
      CString strFileTitle = pFinder->GetFileTitle();
      if ( pFinder->IsDirectory() && !pFinder->IsDots() && strFileTitle != "" )
      {

         CString strSourcePath;
         strSourcePath.Format(_T("%s%c%s"),strRootSourcePath,m_cFolderSeparator,strFileTitle);

         CString strDestinationPath;
         strDestinationPath.Format(_T("%s\\%s"),strRootDestinationPath,strFileTitle);

         folders.emplace_back(strSourcePath,strDestinationPath);
      }
   }
   pFinder->Close();
   delete pFinder;

   std::vector<std::pair<CString,CString>>::iterator iter;
   for ( iter = folders.begin(); iter != folders.end(); iter++ )
   {
      CString strSourcePath      = iter->first;
      CString strDestinationPath = iter->second;


      ::CreateDirectory(strDestinationPath,nullptr);

      GetTemplates(strSourcePath,strDestinationPath,pProgress);
   }
}

void CTemplateManager::GetTemplateFiles(const CString& strSourcePath,const CString& strDestinationPath,IProgressMonitor* pProgress)
{
   CString strTemplateSuffix(m_strExt);

   // 
   std::unique_ptr<CFileFind> pTemplateFinder(CreateFileFinder());
   CString strTemplateFileSpec = strSourcePath + CString(m_cFolderSeparator) + CString(_T("*.*"));

   BOOL bWorkingOnFiles = pTemplateFinder->FindFile(strTemplateFileSpec);
   while ( bWorkingOnFiles )
   {
      bWorkingOnFiles = pTemplateFinder->FindNextFile();
      if (pTemplateFinder->IsDirectory()) continue; // GetTemplates goes through the folders

      CString strRemoteFile = pTemplateFinder->GetFilePath();

      CString strLocalFile = strDestinationPath + _T("\\") + pTemplateFinder->GetFileName();

      CString strMessage;
      strMessage.Format(_T("Downloading %s"),pTemplateFinder->GetFileTitle());
      if (pProgress != nullptr)
      {
         pProgress->put_Message(0,CComBSTR(strMessage));
      }

      BOOL bSuccess = GetFile(strRemoteFile,strLocalFile);

      if ( !bSuccess )
      {
         // Without this, the user would have a configuration with a file missing, and not know it.
         // The caller puts the previous configuration back.
         strMessage.Format(_T("Failed to copy the file %s"),strRemoteFile);
         PGS_THROW(PGS::XCatalogServer, DownloadingFile, strMessage.GetString());
      }
   } // end of while

   pTemplateFinder->Close();
}

////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////////
CFileTemplateManager::CFileTemplateManager(LPCTSTR strExt) :
CTemplateManager(strExt,_T('\\'))
{
}

CFileFind* CFileTemplateManager::CreateFileFinder()
{
   return new CFileFind;
}

BOOL CFileTemplateManager::GetFile(const CString& strSource,const CString& strDestination)
{
   return ::CopyFile(strSource,strDestination,FALSE);
}
