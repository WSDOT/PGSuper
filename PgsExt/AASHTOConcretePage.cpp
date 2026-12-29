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

// AASHTOConcretePage.cpp : implementation file
//

#include <PgsExt\PgsExtLib.h>
#include "resource.h"
#include "PGSuperUnits.h"
#include <PgsExt\ConcreteDetailsDlg.h>
#include <PgsExt\AASHTOConcretePage.h>
#include <System\Tokenizer.h>
#include "CopyConcreteEntry.h"
#include <LRFD\Lrfd.h>
#include <LRFD\ConcreteUtil.h>
#include <EAF\EAFDisplayUnits.h>
#include <EAF\EAFDocument.h>
#include <IFace\Bridge.h>

#include "..\Documentation\PGSuper.hh"

/////////////////////////////////////////////////////////////////////////////
// CAASHTOConcretePage dialog


CAASHTOConcretePage::CAASHTOConcretePage() : CPropertyPage()
{
	//{{AFX_DATA_INIT(CAASHTOConcretePage)
		// NOTE: the ClassWizard will add member initialization here
	//}}AFX_DATA_INIT
   AFX_MANAGE_STATE(AfxGetStaticModuleState());
   Construct(IDD_AASHTO_CONCRETE);
}


void CAASHTOConcretePage::DoDataExchange(CDataExchange* pDX)
{
   CEAFApp* pApp = EAFGetApp();
   const WBFL::Units::IndirectMeasure* pDisplayUnits = pApp->GetDisplayUnits();

   CPropertyPage::DoDataExchange(pDX);

   //{{AFX_DATA_MAP(CAASHTOConcretePage)
   //}}AFX_DATA_MAP
   DDX_Check_Bool(pDX, IDC_HAS_AGG_STRENGTH, m_bHasFct );
   DDX_UnitValueAndTag(pDX, IDC_AGG_STRENGTH, IDC_AGG_STRENGTH_T, m_Fct, pDisplayUnits->Stress );

   if ( pDX->m_bSaveAndValidate && m_bHasFct )
   {
      DDV_UnitValueGreaterThanZero(pDX, IDC_AGG_STRENGTH, m_Fct, pDisplayUnits->Stress );
   }

   if ( !pDX->m_bSaveAndValidate )
   {
      CWnd* pWnd = GetDlgItem(IDC_AGG_STRENGTH);
      pWnd->GetWindowText(m_strFct);
   }

   DDX_Text(pDX, IDC_EC_K1, m_EccK1 );
   DDV_NonNegativeDouble(pDX,IDC_EC_K1,m_EccK1);

   DDX_Text(pDX, IDC_EC_K2, m_EccK2 );
   DDV_NonNegativeDouble(pDX,IDC_EC_K2,m_EccK2);

   DDX_Text(pDX, IDC_CREEP_K1, m_CreepK1 );
   DDV_NonNegativeDouble(pDX,IDC_CREEP_K1,m_CreepK1);

   DDX_Text(pDX, IDC_CREEP_K2, m_CreepK2 );
   DDV_NonNegativeDouble(pDX,IDC_CREEP_K2,m_CreepK2);

   DDX_Text(pDX, IDC_SHRINKAGE_K1, m_ShrinkageK1 );
   DDV_NonNegativeDouble(pDX,IDC_SHRINKAGE_K1,m_ShrinkageK1);

   DDX_Text(pDX, IDC_SHRINKAGE_K2, m_ShrinkageK2 );
   DDV_NonNegativeDouble(pDX,IDC_SHRINKAGE_K2,m_ShrinkageK2);
}


BEGIN_MESSAGE_MAP(CAASHTOConcretePage, CPropertyPage)
	//{{AFX_MSG_MAP(CAASHTOConcretePage)
	ON_BN_CLICKED(ID_HELP, OnHelp)
   ON_BN_CLICKED(IDC_HAS_AGG_STRENGTH,OnAggSplittingStrengthClicked)
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CAASHTOConcretePage message handlers
void CAASHTOConcretePage::OnHelp()
{
   EAFHelp( EAFGetDocument()->GetDocumentationSetName(), IDH_CONCRETE_AASHTO );
}


BOOL CAASHTOConcretePage::OnInitDialog() 
{
	CPropertyPage::OnInitDialog();

   // Specifications before the 2005 interims don't have the factors K1 and K2, so they aren't used for the modulus of elasticity,
   // creep, or shrinkage. Show this by disabling the fields. The values are kept for when a later specification is selected.
   const BOOL bHasFactors = WBFL::LRFD::ConcreteUtil::HasAggregateCorrectionFactors() ? TRUE : FALSE;
   for (UINT nID : { IDC_EC_K1_LABEL, IDC_EC_K1, IDC_EC_K2_LABEL, IDC_EC_K2, IDC_CREEP_K1_LABEL, IDC_CREEP_K1, IDC_CREEP_K2_LABEL, IDC_CREEP_K2,
                     IDC_SHRINKAGE_K1_LABEL, IDC_SHRINKAGE_K1, IDC_SHRINKAGE_K2_LABEL, IDC_SHRINKAGE_K2 })
   {
      GetDlgItem(nID)->EnableWindow(bHasFactors);
   }
   GetDlgItem(IDC_K1K2_NOT_USED)->ShowWindow(bHasFactors ? SW_HIDE : SW_SHOW);

	return TRUE;  // return TRUE unless you set the focus to a control
	              // EXCEPTION: OCX Property Pages should return FALSE
}

BOOL CAASHTOConcretePage::OnSetActive()
{
   CPropertyPage::OnSetActive();

   // the aggregate strength parameters are only applicable to lightweigth concrete
   CConcreteDetailsDlg* pParent = (CConcreteDetailsDlg*)GetParent();
   int nShowCmd = (pParent->m_General.m_Type == pgsTypes::AllLightweight || pParent->m_General.m_Type == pgsTypes::SandLightweight ? SW_SHOW : SW_HIDE);
   GetDlgItem(IDC_HAS_AGG_STRENGTH)->ShowWindow(nShowCmd);
   GetDlgItem(IDC_AGG_STRENGTH)->ShowWindow(nShowCmd);
   GetDlgItem(IDC_AGG_STRENGTH_T)->ShowWindow(nShowCmd);

   if (nShowCmd == SW_SHOW)
   {
      OnAggSplittingStrengthClicked();
   }


   return TRUE;
}

void CAASHTOConcretePage::OnAggSplittingStrengthClicked()
{
   CButton* pButton = (CButton*)GetDlgItem(IDC_HAS_AGG_STRENGTH);
   ASSERT(pButton);
   BOOL bIsChecked = pButton->GetCheck();
   GetDlgItem(IDC_AGG_STRENGTH)->EnableWindow(bIsChecked);
   GetDlgItem(IDC_AGG_STRENGTH_T)->EnableWindow(bIsChecked);
}
