///////////////////////////////////////////////////////////////////////
// Library Editor - Editor for WBFL Library Services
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

// LibraryEditorDoc.cpp : implementation of the CLibraryEditorDoc class
//

#include "stdafx.h"
#include <PsgLib\PsgLib.h>
#include <fstream>

#include <WBFLTools\StructuredStorageShim.h>
#include <System\FileStream.h>
#include <System\StructuredLoadXml.h>
#include <PsgLib\LibraryEditorDoc.h>
#include <PsgLib\BeamFamilyManager.h>

#include <System\FileStream.h>
#include <System\StructuredLoadXml.h>
#include <System\StructuredSaveXml.h>




#include <EAF\EAFApp.h>
#include <EAF\EAFMainFrame.h>

#include "PGSuperLibraryMgrCATID.h"
#include "PGSuperCatCom.h"
#include "PGSpliceCatCom.h"

#include "LibraryEditorStatusBar.h"





// cause the resource control values to be defined
#define APSTUDIO_INVOKED
#undef APSTUDIO_READONLY_SYMBOLS

#include "resource.h"       // main symbols 

#define LIBRARY_PLUGIN_COMMAND_COUNT 256

static const Float64 FILE_VERSION=1.00;

#define ID_LIBEDITORTOOLBAR ID_MAINFRAME_TOOLBAR+1

/////////////////////////////////////////////////////////////////////////////
// CLibraryEditorDoc

IMPLEMENT_DYNCREATE(CLibraryEditorDoc, CEAFDocument)

BEGIN_MESSAGE_MAP(CLibraryEditorDoc, CEAFDocument)
	//{{AFX_MSG_MAP(CLibraryEditorDoc)
		// NOTE - the ClassWizard will add and remove mapping macros here.
		//    DO NOT EDIT what you see in these blocks of generated code!
	//}}AFX_MSG_MAP
	ON_COMMAND(ID_FILE_IMPORT, OnImport)
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CLibraryEditorDoc construction/destruction

CLibraryEditorDoc::CLibraryEditorDoc()
{
   m_LibraryManager.SetName(_T("Master Libraries"));

   // library editor doesn't use the status center
   auto& status_center = GetStatusCenter();
   status_center.Enable(false);

   // Reserve command IDs for document plug ins
   UINT nCommands = GetPluginCommandManager()->ReserveCommandIDRange(LIBRARY_PLUGIN_COMMAND_COUNT);
   ATLASSERT(nCommands == LIBRARY_PLUGIN_COMMAND_COUNT);

   EnableUIHints(FALSE); // not using UIHints feature
}

CLibraryEditorDoc::~CLibraryEditorDoc()
{
}

void CEditableLibrary::FireHeldEvents(const std::vector<const WBFL::EAF::EditPartBase*>& changed)
{
   if (!changed.empty())
   {
      m_Document.SetModifiedFlag();
      m_Document.UpdateAllViews(nullptr); // also when the change comes from Undo or Redo
   }
}

CString CLibraryEditorDoc::GetToolbarSectionName()
{
   return CString(_T("LibraryEditor Toolbars"));
}

CATID CLibraryEditorDoc::GetDocumentPluginCATID()
{
   // all dynamically created plugins used with this document type must
   // belong to the CATID_PGSuperLibraryManagerPlugin category
   return CATID_PGSuperLibraryManagerPlugin;
}

HINSTANCE CLibraryEditorDoc::GetResourceInstance()
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());
   return AfxGetInstanceHandle();
}

/////////////////////////////////////////////////////////////////////////////
// CLibraryEditorDoc diagnostics

#ifdef _DEBUG
void CLibraryEditorDoc::AssertValid() const
{
	CEAFDocument::AssertValid();
}

void CLibraryEditorDoc::Dump(CDumpContext& dc) const
{
	CEAFDocument::Dump(dc);
}
#endif //_DEBUG

/////////////////////////////////////////////////////////////////////////////
// CLibraryEditorDoc commands
BOOL CLibraryEditorDoc::Init()
{
   if ( !__super::Init() )
   {
      return FALSE;
   }

   GetTransactionManager().SetEditTarget(&m_Edits); // until the document is destroyed: m_Edits leaves the transaction manager then
   m_LibraryManager.SetChangeHandler([this](const auto& name, const auto& change)
   {
      WBFL::EAF::EditScope edit(m_Edits, name);
      change();
      edit.Commit();
   });

   if ( FAILED(PGS::Library::BeamFamilyManager::Init(CATID_PGSuperBeamFamily)) )
   {
      return FALSE;
   }

   if ( FAILED(PGS::Library::BeamFamilyManager::Init(CATID_PGSpliceBeamFamily)) )
   {
      return FALSE;
   }

   return TRUE;
}

void CLibraryEditorDoc::DoIntegrateWithUI(BOOL bIntegrate)
{
   __super::DoIntegrateWithUI(bIntegrate);

   CEAFMainFrame* pFrame = EAFGetMainFrame();

   if ( bIntegrate )
   {
      // set up the toolbar here
      {
         AFX_MANAGE_STATE(AfxGetStaticModuleState());
         UINT tbID = pFrame->CreateToolBar(_T("Library"), GetPluginCommandManager());
         m_MyToolBar = pFrame->GetToolBar(tbID);
         m_MyToolBar->LoadToolBar(IDR_LIBEDITORTOOLBAR, nullptr);
         m_MyToolBar->CreateDropDownButton(ID_FILE_OPEN, nullptr, BTNS_DROPDOWN);
      }

      // use our status bar
      CLibraryEditorStatusBar* pSB = new CLibraryEditorStatusBar;
      pSB->Create(pFrame);
      pFrame->SetStatusBar(pSB);
   }
   else
   {
      // remove toolbar here
      pFrame->DestroyToolBar(m_MyToolBar->GetToolBarID());
      m_MyToolBar = nullptr;

      // reset the status bar
      pFrame->SetStatusBar(nullptr);
   }
}

bool CLibraryEditorDoc::WriteTheDocument(WBFL::System::IStructuredSave* pStrSave)
{
   try
   {
      // save editor-specific information
      CEAFApp* pApp = EAFGetApp();
      pStrSave->BeginUnit(_T("LIBRARY_EDITOR"), 1.0);
      if (pApp->GetUnitsMode() == WBFL::EAF::UnitMode::US)
      {
         pStrSave->Property(_T("EDIT_UNITS"), _T("US"));
      }
      else
      {
         pStrSave->Property(_T("EDIT_UNITS"), _T("SI"));
      }

      // save library manager and all the library data
      m_LibraryManager.SaveMe(pStrSave);

      pStrSave->EndUnit();
   }
   catch (const WBFL::System::XStructuredSave& rXSave)
   {
      rXSave; // unused
      AfxMessageBox(_T("Error saving library data. You may have a full hard disk"),MB_OK|MB_ICONEXCLAMATION);
      return false;
   }

   // document is now clean
   SetModifiedFlag(FALSE);

   return true;
}

WBFL::EAF::Broker::LoadResult CLibraryEditorDoc::LoadTheDocument(WBFL::System::IStructuredLoad* pStrLoad)
{
   // the library still loads through COM, so use the WBFLTools persistence shim
   WBFL::EAF::UnitMode unitMode;
   pgslibLoadLibrary(WBFL::Tools::WrapAsCom(pStrLoad),&m_LibraryManager,&unitMode);

   CEAFApp* pApp = EAFGetApp();
   pApp->SetUnitsMode(unitMode);

   m_LibraryManager.EnableEditingForAllEntries(true);

   SetModifiedFlag(FALSE);

   return WBFL::EAF::Broker::LoadResult::Success;
}

void CLibraryEditorDoc::OpenDocumentRootNode(WBFL::System::IStructuredLoad* pStrLoad)
{
   // base class uses app name for unit name...
   // set the state so it gets our name and not the main applications
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   // it is ok if this fails... before moving to the EAF implementation and persisting
   // plug-in data, there was not a structured storage unit that wrapped the entire file
   try
   {
      CEAFDocument::OpenDocumentRootNode(pStrLoad);
      m_bRootNodeOpen = true;
   }
   catch (WBFL::System::XStructuredLoad&)
   {
      m_bRootNodeOpen = false;
   }
}

void CLibraryEditorDoc::CloseDocumentRootNode(WBFL::System::IStructuredLoad* pStrLoad)
{
   // it is ok if this fails... before moving to the EAF implementation and persisting
   // plug-in data, there was not a structured storage unit that wrapped the entire file

   // only call the base-class to EndUnit of the unit was opened
   if ( m_bRootNodeOpen )
   {
      try
      {
         CEAFDocument::CloseDocumentRootNode(pStrLoad);
      }
      catch (WBFL::System::XStructuredLoad&)
      {
      }
   }
}

void CLibraryEditorDoc::OpenDocumentRootNode(WBFL::System::IStructuredSave* pStrSave)
{
   // base class uses app name for unit name...
   // set the state so it gets our name and not the main applications
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   CEAFDocument::OpenDocumentRootNode(pStrSave);
}

void CLibraryEditorDoc::LoadDocumentSettings()
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());
   __super::LoadDocumentSettings();
}

void CLibraryEditorDoc::SaveDocumentSettings()
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());
   __super::SaveDocumentSettings();
}

CString CLibraryEditorDoc::GetDocumentationRootLocation()
{
   CEAFApp* pApp = EAFGetApp();
   return pApp->GetDocumentationRootLocation();
}

CString CLibraryEditorDoc::GetRootNodeName()
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());
   CString strAppUnit = AfxGetApp()->m_pszAppName;
   strAppUnit.Trim();
   strAppUnit.Replace(_T(" "),_T(""));

   return strAppUnit;
}

void CLibraryEditorDoc::OnImport()
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

	// ask user for file name
   CFileDialog  fildlg(TRUE,_T("pgs"),nullptr,OFN_FILEMUSTEXIST|OFN_HIDEREADONLY,
                   _T("PGSuper Project File (*.pgs)|*.pgs|PGSplice Project File (*.spl)|*.spl||"));
   INT_PTR stf = fildlg.DoModal();
   if (stf==IDOK)
   {
      CString rPath;
      rPath = fildlg.GetPathName();

      CString real_file_name = rPath;

      {
         // NOTE: Although it looks innocent, this control block is very important!!
         // This is because the file must be closed before the temp
         // file can be deleted

         WBFL::System::FileStream file;
         if ( !file.open(real_file_name) )
         {
            HandleOpenDocumentError( PersistenceError::CantOpen, rPath );
            ASSERT(FALSE);
         }
         else
         {
            try
            {
               WBFL::System::StructuredLoadXml load;
               load.BeginLoad(&file);

               {
                  // the library entries still load through COM, so use the WBFLTools persistence shim
                  CComPtr<IStructuredLoad> pStrLoad = WBFL::Tools::WrapAsCom(&load);

                  // advance the structured load pointer to the correct point for agent
                  HRESULT hrPGSuper  = pStrLoad->BeginUnit(_T("PGSuper"));
                  HRESULT hrPGSplice = pStrLoad->BeginUnit(_T("PGSplice"));
                  if ( FAILED(hrPGSuper) && FAILED(hrPGSplice) )
                  {
                     WBFL::Tools::ThrowIfLoadFailed(hrPGSuper);
                  }

                  Float64 ver;
                  pStrLoad->get_Version(&ver);
                  if(ver < FILE_VERSION)
                  {
                     return;
                  }

                  if ( 1.0 < ver )
                  {
                     CComVariant var;
                     var.vt = VT_BSTR;
                     WBFL::Tools::ThrowIfLoadFailed(pStrLoad->get_Property(_T("Version"),&var));
                     WBFL::Tools::ThrowIfLoadFailed(pStrLoad->BeginUnit(_T("Broker")));
                     WBFL::Tools::ThrowIfLoadFailed(pStrLoad->BeginUnit(_T("Agent")));
                     WBFL::Tools::ThrowIfLoadFailed(pStrLoad->get_Property(_T("CLSID"),&var));
                  }

                  if ( !psglibImportEntries(pStrLoad,&m_LibraryManager,EAFGetApp()->GetNotificationService()) )
                  {
                     throw WBFL::System::XStructuredLoad(WBFL::System::XStructuredLoad::Reason::Unspecified, _T(__FILE__), __LINE__);
                  }
               }

               load.EndLoad();
            }
            catch(WBFL::System::XStructuredLoad& e)
            {
               HandleOpenDocumentError( GetPersistenceError(e), rPath );
               ASSERT(FALSE);
            }
         }
      }

      SetModifiedFlag();
      UpdateAllViews(0,0);
   }
}

void CLibraryEditorDoc::HandleOpenDocumentError( PersistenceError error, LPCTSTR lpszPathName )
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());
   CString msg1;
   switch( error )
   {
   case PersistenceError::CantOpen:
      AfxFormatString1( msg1, IDS_E_READ, lpszPathName );
      break;

   case PersistenceError::FileNotFound:
      AfxFormatString1( msg1, IDS_E_FILENOTFOUND, lpszPathName );
      break;

   case PersistenceError::InvalidFormat:
      AfxFormatString1( msg1, IDS_E_INVALIDFORMAT, lpszPathName );
      break;

   case PersistenceError::BadVersion:
      AfxFormatString1( msg1, IDS_E_INVALIDVERSION, lpszPathName );
      break;

   case PersistenceError::AlreadyReported:
      AfxFormatString1( msg1, IDS_E_USERDEFINED, lpszPathName );
      break;

   default:
      AfxFormatString1( msg1, IDS_E_READ, lpszPathName );
      break;
   }

   AfxMessageBox( msg1 );
}

void CLibraryEditorDoc::HandleSaveDocumentError( PersistenceError error, LPCTSTR lpszPathName )
{
   CString msg1;
   switch( error )
   {
   case PersistenceError::CantOpen:
      AfxFormatString1( msg1, IDS_E_FILENOTFOUND, lpszPathName );
      break;

   case PersistenceError::BadWrite:
      AfxFormatString1( msg1, IDS_E_WRITE, lpszPathName );
      break;

   default:
      AfxFormatString1( msg1, IDS_E_WRITE, lpszPathName );
      break;
   }

   AfxMessageBox( msg1 );
}

BOOL CLibraryEditorDoc::GetStatusBarMessageString(UINT nID,CString& rMessage) const
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());
   return __super::GetStatusBarMessageString(nID,rMessage);
}

BOOL CLibraryEditorDoc::GetToolTipMessageString(UINT nID, CString& rMessage) const
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());
   return __super::GetToolTipMessageString(nID,rMessage);
}
