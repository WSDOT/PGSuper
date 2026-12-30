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

// LibraryEditorDoc.h : interface of the CLibraryEditorDoc class
//
/////////////////////////////////////////////////////////////////////////////

#if !defined(AFX_LIBRARYEDITORDOC_H__340EC2FE_20E1_11D2_9D35_00609710E6CE__INCLUDED_)
#define AFX_LIBRARYEDITORDOC_H__340EC2FE_20E1_11D2_9D35_00609710E6CE__INCLUDED_

#if _MSC_VER >= 1000
#pragma once
#endif // _MSC_VER >= 1000
#include "PsgLibLib.h"

#include <PsgLib\ISupportLibraryManager.h>
#include <PsgLib\LibraryManager.h>
#include <PsgLib\LibraryEditPart.h>

#include <EAF\EAFDocument.h>

class CLibraryEditorDoc;

/// The input of a library document: its libraries. Every change to an entry is an edit of it, so it can be undone.
/// There are no rules about the libraries as a whole: the dialogs check the entries.
class CEditableLibrary : public WBFL::EAF::EditableInput
{
public:
   CEditableLibrary(CLibraryEditorDoc& document, psgLibraryManager* const& pLibraries) : m_Document(document), m_Libraries(*this, pLibraries) {}

protected:
   void Validate(WBFL::System::ValidationReport& report) const override {}
   void FireHeldEvents(const std::vector<const WBFL::EAF::EditPartBase*>& changed) override;

private:
   CLibraryEditorDoc& m_Document;
   CLibraryEditPart m_Libraries;
};

class PSGLIBCLASS CLibraryEditorDoc  : public CEAFDocument , public libISupportLibraryManager
{
protected: // create from serialization only
	CLibraryEditorDoc();
	DECLARE_DYNCREATE(CLibraryEditorDoc)

// Attributes
public:

// Operations
public:
   virtual BOOL Init(); 

// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CLibraryEditorDoc)
	public:
	//}}AFX_VIRTUAL

   // CEAFDocument pure-virtual functions
   virtual bool WriteTheDocument(WBFL::System::IStructuredSave* pStrSave) override;
   virtual WBFL::EAF::Broker::LoadResult LoadTheDocument(WBFL::System::IStructuredLoad* pStrLoad) override;
   virtual void OpenDocumentRootNode(WBFL::System::IStructuredLoad* pStrLoad) override;
   virtual void CloseDocumentRootNode(WBFL::System::IStructuredLoad* pStrLoad) override;
   virtual void OpenDocumentRootNode(WBFL::System::IStructuredSave* pStrSave) override;

   virtual CString GetRootNodeName();
   virtual BOOL GetStatusBarMessageString(UINT nID,CString& rMessage) const;
   virtual BOOL GetToolTipMessageString(UINT nID, CString& rMessage) const;

   virtual void LoadDocumentSettings();
   virtual void SaveDocumentSettings();

   virtual CString GetDocumentationRootLocation();

   void OnImport(); // import library entries (command handler)

// Implementation
public:
	virtual ~CLibraryEditorDoc();
#ifdef _DEBUG
	virtual void AssertValid() const;
	virtual void Dump(CDumpContext& dc) const;
#endif

   IndexType GetNumberOfLibraryManagers() const {return 1;}
   WBFL::Library::LibraryManager* GetLibraryManager(IndexType n){ASSERT(n!=1); return &m_LibraryManager;}
   WBFL::Library::LibraryManager* GetTargetLibraryManager(){return &m_LibraryManager;}
   psgLibraryManager* GetLibraryManager(){return &m_LibraryManager;}

public:
   void HandleOpenDocumentError( PersistenceError error, LPCTSTR lpszPathName ) override;
   void HandleSaveDocumentError( PersistenceError error, LPCTSTR lpszPathName ) override;

private:
   std::shared_ptr<WBFL::EAF::ToolBar> m_MyToolBar;
   bool m_bRootNodeOpen = false; // keeps track of the state of BeginUnit for the root node

protected:
   psgLibraryManager m_LibraryManager;

private:
   psgLibraryManager* const m_pLibraryManager = &m_LibraryManager;
   CEditableLibrary m_Edits{ *this, m_pLibraryManager }; // after the libraries, whose earlier contents are in the Undo list

protected:

   virtual CString GetToolbarSectionName() override;
   virtual void DoIntegrateWithUI(BOOL bIntegrate);

   virtual CATID GetDocumentPluginCATID();
   virtual HINSTANCE GetResourceInstance();

// Generated message map functions
protected:
	//{{AFX_MSG(CLibraryEditorDoc)
		// NOTE - the ClassWizard will add and remove member functions here.
		//    DO NOT EDIT what you see in these blocks of generated code !
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()
};

/////////////////////////////////////////////////////////////////////////////

//{{AFX_INSERT_LOCATION}}
// Microsoft Developer Studio will insert additional declarations immediately before the previous line.

#endif // !defined(AFX_LIBRARYEDITORDOC_H__340EC2FE_20E1_11D2_9D35_00609710E6CE__INCLUDED_)
