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

// LiveLoadDistFactorsDlg.cpp : implementation file
//

#include "stdafx.h"
#include <EAF\EAFExceptions.h>
#include "PGSuperApp.h"
#include "LiveLoadDistFactorsDlg.h"

#include "LLDFFillDlg.h"

#include <EAF/AutoProgress.h>
#include <EAF\EAFDocument.h>

#include <IFace/Tools.h>
#include <IFace\Project.h>
#include <IFace\DistributionFactors.h>
#include <IFace\Bridge.h>


// functions for ordering distribution factor method
inline int GetIntForDfMethod(pgsTypes::DistributionFactorMethod method)
{
   if (method==pgsTypes::Calculated)
   {
      return 0;
   }
   else if (method==pgsTypes::DirectlyInput)
   {
      return 2;
   }
   else if (method==pgsTypes::LeverRule)
   {
      return 1;
   }
   else
   {
      ATLASSERT(false);
      return 0;
   }
}

inline pgsTypes::DistributionFactorMethod GetDfMethodForInt(int method)
{
   if (method==0)
   {
      return pgsTypes::Calculated;
   }
   else if (method==2)
   {
      return pgsTypes::DirectlyInput;
   }
   else if (method==1)
   {
      return pgsTypes::LeverRule;
   }
   else
   {
      ATLASSERT(false);
      return pgsTypes::Calculated;
   }
}


/////////////////////////////////////////////////////////////////////////////
// CLiveLoadDistFactorsDlg dialog

CLiveLoadDistFactorsDlg::CLiveLoadDistFactorsDlg(CWnd* pParent /*=nullptr*/)
	: CDialog(CLiveLoadDistFactorsDlg::IDD, pParent)
{
	//{{AFX_DATA_INIT(CLiveLoadDistFactorsDlg)
	//}}AFX_DATA_INIT
}

CLiveLoadDistFactorsDlg::~CLiveLoadDistFactorsDlg()
{
}


void CLiveLoadDistFactorsDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialog::DoDataExchange(pDX);
	//{{AFX_DATA_MAP(CLiveLoadDistFactorsDlg)
	//}}AFX_DATA_MAP

   // Translate df calculation method and action to get correct ordering
   int action, method;
   if ( !pDX->m_bSaveAndValidate )
   {
      action = GetIntForLldfAction(m_RangeOfApplicabilityAction);
      method = GetIntForDfMethod(m_BridgeDesc.GetDistributionFactorMethod());
   }

   DDX_CBIndex(pDX, IDC_ROA_CB, action );
   DDX_Radio(pDX, IDC_LLDF_COMPUTE, method );

   pgsTypes::DistributionFactorMethod lldf_method = GetDfMethodForInt(method);

   if ( pDX->m_bSaveAndValidate )
   {
      m_RangeOfApplicabilityAction = GetLldfActionForInt(action);

      m_BridgeDesc.SetDistributionFactorMethod(lldf_method);
   }

   SpanIndexType nspans = m_BridgeDesc.GetSpanCount();

   if ( pDX->m_bSaveAndValidate)
   {
      // only save user-input data if dialog closes using user input setting
      if ( lldf_method==pgsTypes::DirectlyInput )
      {
         for (GirderGridIterator it=m_GirderGrids.begin(); it!=m_GirderGrids.end(); it++)
         {
            it->get()->GetData(&m_BridgeDesc);
         }

         for (PierGridIterator it=m_PierGrids.begin(); it!=m_PierGrids.end(); it++)
         {
            it->get()->GetData(&m_BridgeDesc);
         }
      }
   }
   else
   {
      for (GirderGridIterator it=m_GirderGrids.begin(); it!=m_GirderGrids.end(); it++)
      {
         it->get()->FillGrid(&m_BridgeDesc);
      }

      for (PierGridIterator it=m_PierGrids.begin(); it!=m_PierGrids.end(); it++)
      {
         it->get()->FillGrid(&m_BridgeDesc);
      }
   }

	// validation routine for CGXTabWnd controls
	DDV_GXTabWnd(pDX, &m_LldfTabWnd);
}
 

BEGIN_MESSAGE_MAP(CLiveLoadDistFactorsDlg, CDialog)
	//{{AFX_MSG_MAP(CLiveLoadDistFactorsDlg)
	ON_BN_CLICKED(IDC_LLDF_COMPUTE, OnMethod)
	ON_BN_CLICKED(IDC_LLDF_INPUT, OnMethod)
	ON_BN_CLICKED(IDC_LLDF_LEVER_RULE, OnMethod)
	ON_COMMAND(ID_HELP, OnHelp)
   ON_WM_NCACTIVATE()
	//}}AFX_MSG_MAP
   ON_BN_CLICKED(IDC_LLDF_FILL2, &CLiveLoadDistFactorsDlg::OnBnClickedLldfFillButton)
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CLiveLoadDistFactorsDlg message handlers

BOOL CLiveLoadDistFactorsDlg::OnInitDialog() 
{
   m_LldfTabWnd.SubclassDlgItem(IDC_LLDF_TABW, this);

   GET_IFACE(IBridge,pBridge);

   // Init Girder grids
   SpanIndexType nspans = m_BridgeDesc.GetSpanCount();
   for (SpanIndexType ispan=0; ispan<nspans; ispan++)
   {
      // Create pier tab and grid
      CLLDFPierGrid* ppiergrid = new CLLDFPierGrid();

	   ppiergrid->Create(0, CRect(0,0,1,1), &m_LldfTabWnd, m_LldfTabWnd.GetNextID());

      CString pier_name;
      pier_name.Format(_T("%s"), LABEL_PIER_EX(ispan==0, ispan));
   	m_LldfTabWnd.AttachWnd(ppiergrid, pier_name);

      ppiergrid->CustomInit(ispan);

      m_PierGrids.push_back( std::shared_ptr<CLLDFPierGrid>(ppiergrid) );

      // Create span tab and grid
      CLLDFGrid* pgrid = new CLLDFGrid();

	   pgrid->Create(0, CRect(0,0,1,1), &m_LldfTabWnd, m_LldfTabWnd.GetNextID());

      CString span_name;
      span_name.Format(_T("Span %s"), LABEL_SPAN(ispan));
   	m_LldfTabWnd.AttachWnd(pgrid, span_name);

      bool bNegMoments = pBridge->ProcessNegativeMoments(ispan);

      pgrid->CustomInit(ispan,bNegMoments);

      m_GirderGrids.push_back( std::shared_ptr<CLLDFGrid>(pgrid) );
   }

   // Init end pier tab and grid
   CLLDFPierGrid* pgrid = new CLLDFPierGrid();

	pgrid->Create(0, CRect(0,0,1,1), &m_LldfTabWnd, m_LldfTabWnd.GetNextID());

   CString pier_name;
   pier_name.Format(_T("%s"), LABEL_PIER_EX(true,nspans));
   m_LldfTabWnd.AttachWnd(pgrid, pier_name);

   pgrid->CustomInit(nspans);

   m_PierGrids.push_back( std::shared_ptr<CLLDFPierGrid>(pgrid) );


	CDialog::OnInitDialog();

   // Deal with scroll bars
   // Max grid height will be the same for both piers and girders
   int growhgt(0);
   for (GirderGridIterator ig=m_GirderGrids.begin(); ig!=m_GirderGrids.end(); ig++)
   {
      ROWCOL nrows = ig->get()->GetRowCount();
      growhgt = Max(growhgt, ig->get()->CalcSumOfRowHeights(0,nrows-1)); 
   }

   m_LldfTabWnd.ShowScrollBar(SB_HORZ, FALSE);

   CRect trect;
   m_LldfTabWnd.GetInsideRect(trect);

   if (growhgt < trect.Height())
   {
      m_LldfTabWnd.ShowScrollBar(SB_VERT, FALSE);
   }

   m_LldfTabWnd.SwitchTab(1); // set to span 1
	m_LldfTabWnd.SetFocus();

   OnMethod();

   if (m_bFill) PostMessage(WM_COMMAND, MAKEWPARAM(IDC_LLDF_FILL2, BN_CLICKED), (LPARAM)GetDlgItem(IDC_LLDF_FILL2)->GetSafeHwnd()); // after this window is shown

	return TRUE;  // return TRUE unless you set the focus to a control
	              // EXCEPTION: OCX Property Pages should return FALSE
}

void CLiveLoadDistFactorsDlg::OnMethod() 
{
   DealWithGridStates();

   BOOL bEnable = IsDlgButtonChecked(IDC_LLDF_COMPUTE);

   GetDlgItem(IDC_ROA_STATIC)->EnableWindow(bEnable);
   GetDlgItem(IDC_ROA_CB)->EnableWindow(bEnable);
}

void CLiveLoadDistFactorsDlg::OnHelp() 
{
   EAFHelp( EAFGetDocument()->GetDocumentationSetName(), IDH_DISTRIBUTION_FACTORS );
}

BOOL CLiveLoadDistFactorsDlg::OnNcActivate(BOOL bActive)
{
	if (GXDiscardNcActivate())
		return TRUE;

	return CDialog::OnNcActivate(bActive);
}

void CLiveLoadDistFactorsDlg::DealWithGridStates()
{
	BOOL bEnable = IsDlgButtonChecked(IDC_LLDF_INPUT);

   GetDlgItem(IDC_LLDF_FILL2)->EnableWindow(bEnable);
   GetDlgItem(IDC_USER_LLDF_NOTE)->EnableWindow(bEnable);

   m_LldfTabWnd.ShowWindow((SW_SHOW));

   CEnableGrid* pGrid = (CEnableGrid*)m_LldfTabWnd.GetActivePane();
   pGrid->Enable(bEnable);
   m_LldfTabWnd.GetBeam().EnableWindow(bEnable);
}

void CLiveLoadDistFactorsDlg::OnBnClickedLldfFillButton()
{
   CLLDFFillDlg dlg;
   dlg.m_RangeOfApplicabilityAction = m_RangeOfApplicabilityAction;
   dlg.m_pBridgeDesc = &m_BridgeDesc;
   if ( dlg.DoModal() == IDOK )
   {
      // dialog returns list of girders to be modified
      SpanKeyList spans = dlg.GetSpanKeys();
      PierGirderList piers = dlg.GetPierGirders();

      pgsTypes::DistributionFactorMethod method = dlg.GetDistributionFactorMethod();
      if (method==pgsTypes::DirectlyInput)
      {
         // Direct input - girders first
         for (SpanKeyIterator sit=spans.begin(); sit!=spans.end(); sit++)
         {
            const CSpanKey& spanKey = *sit;
            CLLDFGrid* pGrid = m_GirderGrids[spanKey.spanIndex].get();
            pGrid->SetGirderLLDF( spanKey.girderIndex, dlg.m_UserInputValue );
         }

         // Piers
         for (PierGirderIterator sit=piers.begin(); sit!=piers.end(); sit++)
         {
            const PierGirderType& sg = *sit;
            CLLDFPierGrid* pGrid = m_PierGrids[sg.Pier].get();
            pGrid->SetGirderLLDF( sg.Girder, dlg.m_UserInputValue );
         }
      }
      else
      {
         // Computed either by lever rule or LRFD
         DistributionFactorTable rows;
         for (const auto& spanKey : spans) rows.Spans.push_back({ spanKey });
         for (const auto& pg : piers) rows.Piers.push_back({ pg.Pier, pg.Girder });

         // This can take some time.
         GET_IFACE(IEAFProgress,pProgress);
         WBFL::EAF::AutoProgress ap(pProgress,0);
         pProgress->UpdateMessage(_T("Computing Distribution Factors..."));

         try
         {
            // The project isn't changed. The grids keep the values. Rows of girders that a span doesn't have are gone after this.
            GET_IFACE(IDistributionFactorInput,pInput);
            rows = pInput->Calculate(method, dlg.GetRangeOfApplicabilityAction(), std::move(rows));

            for (const auto& row : rows.Spans)
            {
               SpanLLDF lldf;
               lldf.sgPMService = row.PositiveMoment.Strength;
               lldf.sgNMService = row.NegativeMoment.Strength;
               lldf.sgVService  = row.Shear.Strength;
               lldf.sgPMFatigue = row.PositiveMoment.Fatigue;
               lldf.sgNMFatigue = row.NegativeMoment.Fatigue;
               lldf.sgVFatigue  = row.Shear.Fatigue;
               m_GirderGrids[row.Span.spanIndex]->SetGirderLLDF(row.Span.girderIndex, lldf);
            }

            for (const auto& row : rows.Piers)
            {
               PierLLDF lldf;
               lldf.pgNMService = row.NegativeMoment.Strength;
               lldf.pgNMFatigue = row.NegativeMoment.Fatigue;
               m_PierGrids[row.Pier]->SetGirderLLDF(row.Girder, lldf);
            }
         }
         catch (const WBFL::EAF::XUnwind& e)
         {
            // everything is as it was before
            ::AfxMessageBox((e.GetUserMessage() + _T("\nGrid input values will not be updated.\n")).c_str(), MB_OK);
         }
         // anything else is unexpected. TryOut has put the project back, and the program's error handling does the rest
      }
   }
}
