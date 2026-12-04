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

// BridgeDescDlg.cpp : implementation file
//

#include "stdafx.h"
#include "PGSuperApp.h"
#include "resource.h"
#include "BridgeDescDlg.h"
#include "Utilities.h"
#include <PsgLib\DeckRebarData.h>

#include "PGSuperDocBase.h"


/////////////////////////////////////////////////////////////////////////////
// CBridgeDescDlg

IMPLEMENT_DYNAMIC(CBridgeDescDlg, CPropertySheet)

CBridgeDescDlg::CBridgeDescDlg(const CBridgeDescription2& bridgeDesc,CWnd* pParentWnd, UINT iSelectPage)
	:CPropertySheet(_T("Bridge Description"), pParentWnd, iSelectPage)
{
   SetBridgeDescription(bridgeDesc);
   Init();
}

CBridgeDescDlg::~CBridgeDescDlg()
{
   DestroyExtensionPages();
}

INT_PTR CBridgeDescDlg::DoModal()
{
   INT_PTR result = CPropertySheet::DoModal();
   if ( result == IDOK )
   {
      NotifyExtensionPages();
   }

   return result;
}

void CBridgeDescDlg::SetBridgeDescription(const CBridgeDescription2& bridgeDesc)
{
   m_BridgeDesc = bridgeDesc;
}

const CBridgeDescription2& CBridgeDescDlg::GetBridgeDescription()
{
   return m_BridgeDesc;
}

void CBridgeDescDlg::Init()
{
   m_psh.dwFlags |= PSH_HASHELP | PSH_NOAPPLYNOW;

   m_GeneralPage.m_psp.dwFlags        |= PSP_HASHELP;
   m_FramingPage.m_psp.dwFlags        |= PSP_HASHELP;
   m_RailingSystemPage.m_psp.dwFlags  |= PSP_HASHELP;
   m_DeckDetailsPage.m_psp.dwFlags    |= PSP_HASHELP;
   m_DeckRebarPage.m_psp.dwFlags      |= PSP_HASHELP;
   m_EnvironmentalPage.m_psp.dwFlags  |= PSP_HASHELP;
   m_BridgeDescrBearings.m_psp.dwFlags      |= PSP_HASHELP;

   m_PageManager.AddPage(_T("General"), &m_GeneralPage );
   m_PageManager.AddPage(_T("Framing"), &m_FramingPage );
   m_PageManager.AddPage(_T("RailingSystem"), &m_RailingSystemPage );
   m_PageManager.AddPage(_T("DeckDetails"), &m_DeckDetailsPage );
   m_PageManager.AddPage(_T("DeckRebar"), &m_DeckRebarPage );
   m_PageManager.AddPage(_T("Bearings"), &m_BridgeDescrBearings );
   m_PageManager.AddPage(_T("Environmental"), &m_EnvironmentalPage );

   CreateExtensionPages();
   m_PageManager.Commit(this);
}

void CBridgeDescDlg::CreateExtensionPages()
{
   CEAFDocument* pEAFDoc = EAFGetDocument();
   CPGSDocBase* pDoc = (CPGSDocBase*)pEAFDoc;

   const std::map<IDType,IEditBridgeCallback*>& callbacks = pDoc->GetEditBridgeCallbacks();
   std::map<IDType,IEditBridgeCallback*>::const_iterator callbackIter(callbacks.begin());
   std::map<IDType,IEditBridgeCallback*>::const_iterator callbackIterEnd(callbacks.end());
   for ( ; callbackIter != callbackIterEnd; callbackIter++ )
   {
      IEditBridgeCallback* pCallback = callbackIter->second;
      CPropertyPage* pPage = pCallback->CreatePropertyPage(this);
      if ( pPage )
      {
         EditBridgeExtension extension;
         extension.callbackID = callbackIter->first;
         extension.pCallback = pCallback;
         extension.pPage = pPage;
         m_ExtensionPages.push_back(extension);

         CString name(pCallback->GetPropertyPageName().c_str());
         if ( name.IsEmpty() )
         {
            name.Format(_T("Extension%d"), callbackIter->first);
         }
         m_PageManager.InsertExtensionPage(name, pPage, pCallback->GetPropertyPagePosition());
      }
   }
}

void CBridgeDescDlg::DestroyExtensionPages()
{
   std::vector<EditBridgeExtension>::iterator extIter(m_ExtensionPages.begin());
   std::vector<EditBridgeExtension>::iterator extIterEnd(m_ExtensionPages.end());
   for ( ; extIter != extIterEnd; extIter++ )
   {
      CPropertyPage* pPage = extIter->pPage;
      delete pPage;
   }
   m_ExtensionPages.clear();
}

const std::vector<EditBridgeExtension>& CBridgeDescDlg::GetExtensionPages() const
{
   return m_ExtensionPages;
}

std::vector<EditBridgeExtension>& CBridgeDescDlg::GetExtensionPages()
{
   return m_ExtensionPages;
}

std::unique_ptr<WBFL::EAF::Transaction> CBridgeDescDlg::GetExtensionPageTransaction()
{
   if ( 0 < m_Macro.GetTxnCount() )
   {
      return m_Macro.CreateClone();
   }
   else
   {
      return nullptr;
   }
}

void CBridgeDescDlg::NotifyExtensionPages()
{
   std::vector<EditBridgeExtension>::iterator pageIter(m_ExtensionPages.begin());
   std::vector<EditBridgeExtension>::iterator pageIterEnd(m_ExtensionPages.end());
   for ( ; pageIter != pageIterEnd; pageIter++ )
   {
      IEditBridgeCallback* pCallback = pageIter->pCallback;
      CPropertyPage* pPage = pageIter->pPage;
      std::unique_ptr<WBFL::EAF::Transaction> pTxn = pCallback->OnOK(pPage,this);
      if ( pTxn )
      {
         m_Macro.AddTransaction(std::move(pTxn));
      }
   }

   // Capture any transactions related to extenion pages on the Pier dialog opened from the framing grid
   m_FramingPage.m_Grid.GetTransactions(m_Macro);
}

BEGIN_MESSAGE_MAP(CBridgeDescDlg, CPropertySheet)
	//{{AFX_MSG_MAP(CBridgeDescDlg)
		// NOTE - the ClassWizard will add and remove mapping macros here.
	//}}AFX_MSG_MAP
   WBFL_ON_PROPSHEET_OK
	ON_MESSAGE(WM_KICKIDLE,OnKickIdle)
END_MESSAGE_MAP()

LRESULT CBridgeDescDlg::OnKickIdle(WPARAM wp, LPARAM lp)
{
   // The CPropertySheet::OnKickIdle method calls GetActivePage()
   // which doesn't work with extension pages. Since GetActivePage
   // is not virtual, we have to replace the implementation of
   // OnKickIdle.
   // The same problem exists with OnCommandHelp

	ASSERT_VALID(this);

   auto* pPage = GetPage(GetActiveIndex());

	/* Forward the message on to the active page of the property sheet */
	if( pPage != nullptr )
	{
		//ASSERT_VALID(pPage);
		return pPage->SendMessage( WM_KICKIDLE, wp, lp );
	}
	else
   {
		return 0;
   }
}

/////////////////////////////////////////////////////////////////////////////
// CBridgeDescDlg message handlers
BOOL CBridgeDescDlg::OnInitDialog()
{
	CPropertySheet::OnInitDialog();

   AFX_MANAGE_STATE(AfxGetStaticModuleState());
   HICON hIcon = (HICON)LoadImage(AfxGetResourceHandle(),MAKEINTRESOURCE(IDI_EDIT_BRIDGE),IMAGE_ICON,0,0,LR_DEFAULTSIZE);
   SetIcon(hIcon,FALSE);

   UpdateData(FALSE); // calls DoDataExchange
	
	return TRUE;  // return TRUE unless you set the focus to a control
	              // EXCEPTION: OCX Property Pages should return FALSE
}

BOOL CBridgeDescDlg::OnOK()
{
   if (!UpdateData(TRUE))
      return TRUE;

   for (PierIndexType pierIdx = 0; pierIdx < m_BridgeDesc.GetPierCount(); ++pierIdx)
   {
      if (!ValidateBearingLineGirderSpacing(*m_BridgeDesc.GetPier(pierIdx)))
         return TRUE;
   }

   return FALSE;
}

void CBridgeDescDlg::DoDataExchange(CDataExchange* pDX)
{
   // Call UpdateData on the active page because the
   // various pages depend on each other. This gets
   // all values out of the controls
   //
   // NOTE: if there is an error on the active page
   // the error message dialog gets displayed twice.
   // Once when this UpdateData is called and once
   // after this method returns and MFC processes
   // the OnKillActive message which inturn calls
   // UpdateData again.
   CPropertySheet::DoDataExchange(pDX);
   if ( pDX->m_bSaveAndValidate )
   {
      // force the active page to update its data
      auto* pPage = GetPage(GetActiveIndex());
      if ( pPage && !pPage->UpdateData(TRUE) )
      {
         pDX->Fail();
      }
   }
}
