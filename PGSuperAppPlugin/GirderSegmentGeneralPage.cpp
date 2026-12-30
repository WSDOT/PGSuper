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

// GirderSegmentGeneralPage.cpp : implementation file
//

#include "stdafx.h"

#include "GirderSegmentGeneralPage.h"
#include "GirderSegmentDlg.h"

#include <IFace/Tools.h>
#include <EAF\EAFDisplayUnits.h>
#include <IFace\Project.h>
#include <IFace\Bridge.h>
#include <IFace\BeamFactory.h>
#include <Beams\Helper.h>

#include <PgsExt\ConcreteDetailsDlg.h>

#include <psgLib/SpecLibraryEntry.h>

#include <System\Tokenizer.h>
#include <System\AutoVariable.h>

#include "TimelineEventDlg.h"

#include <EAF\EAFDocument.h>


// CGirderSegmentGeneralPage dialog

IMPLEMENT_DYNAMIC(CGirderSegmentGeneralPage, CPropertyPage)

CGirderSegmentGeneralPage::CGirderSegmentGeneralPage()
	: CPropertyPage(CGirderSegmentGeneralPage::IDD)
{
   m_bWasEventCreated = false;
}

CGirderSegmentGeneralPage::~CGirderSegmentGeneralPage()
{
}

void CGirderSegmentGeneralPage::DoDataExchange(CDataExchange* pDX)
{
	CPropertyPage::DoDataExchange(pDX);

   DDX_Control(pDX, IDC_CONSTRUCTION_EVENT, m_cbConstruction);
   DDX_Control(pDX, IDC_ERECTION_EVENT, m_cbErection);

   DDX_Control(pDX, IDC_EC,      m_ctrlEc);
	DDX_Control(pDX, IDC_ECI,     m_ctrlEci);
	DDX_Control(pDX, IDC_MOD_EC,  m_ctrlEcCheck);
	DDX_Control(pDX, IDC_MOD_ECI, m_ctrlEciCheck);
   DDX_Control(pDX, IDC_GIRDER_FC, m_ctrlFc);
	DDX_Control(pDX, IDC_FCI, m_ctrlFci);

   DDX_Control(pDX, IDC_LEFT_PRISMATIC_LENGTH,  m_ctrlSectionLength[pgsTypes::sztLeftPrismatic]);
   DDX_Control(pDX, IDC_LEFT_TAPERED_LENGTH,    m_ctrlSectionLength[pgsTypes::sztLeftTapered]);
   DDX_Control(pDX, IDC_RIGHT_TAPERED_LENGTH,   m_ctrlSectionLength[pgsTypes::sztRightTapered]);
   DDX_Control(pDX, IDC_RIGHT_PRISMATIC_LENGTH, m_ctrlSectionLength[pgsTypes::sztRightPrismatic]);

   DDX_Control(pDX, IDC_LEFT_PRISMATIC_HEIGHT,  m_ctrlSectionHeight[pgsTypes::sztLeftPrismatic]);
   DDX_Control(pDX, IDC_LEFT_TAPERED_HEIGHT,    m_ctrlSectionHeight[pgsTypes::sztLeftTapered]);
   DDX_Control(pDX, IDC_RIGHT_TAPERED_HEIGHT,   m_ctrlSectionHeight[pgsTypes::sztRightTapered]);
   DDX_Control(pDX, IDC_RIGHT_PRISMATIC_HEIGHT, m_ctrlSectionHeight[pgsTypes::sztRightPrismatic]);

   DDX_Control(pDX, IDC_LEFT_PRISMATIC_FLANGE_DEPTH,  m_ctrlBottomFlangeDepth[pgsTypes::sztLeftPrismatic]);
   DDX_Control(pDX, IDC_LEFT_TAPERED_FLANGE_DEPTH,    m_ctrlBottomFlangeDepth[pgsTypes::sztLeftTapered]);
   DDX_Control(pDX, IDC_RIGHT_TAPERED_FLANGE_DEPTH,   m_ctrlBottomFlangeDepth[pgsTypes::sztRightTapered]);
   DDX_Control(pDX, IDC_RIGHT_PRISMATIC_FLANGE_DEPTH, m_ctrlBottomFlangeDepth[pgsTypes::sztRightPrismatic]);

   DDX_Control(pDX,IDC_START_SLAB_OFFSET,m_ctrlStartHaunch);
   DDX_Control(pDX,IDC_END_SLAB_OFFSET,m_ctrlEndHaunch);

   
   auto pBroker = EAFGetBroker();
   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);

   pgsTypes::SegmentVariationType variationType;
   std::array<Float64, 4> VariationLength;
   std::array<Float64, 4> VariationHeight;
   std::array<Float64, 4> VariationBottomFlangeDepth;
   bool bBottomFlangeDepth = false;

   if ( !pDX->m_bSaveAndValidate )
   {
      variationType = pSegment->GetVariationType();
      bBottomFlangeDepth = pSegment->IsVariableBottomFlangeDepthEnabled();
      for ( int i = 0; i < 4; i++ )
      {
         pSegment->GetVariationParameters(pgsTypes::SegmentZoneType(i),false,&VariationLength[i],&VariationHeight[i],&VariationBottomFlangeDepth[i]);
      }
   }

   DDX_Check_Bool(pDX,IDC_BOTTOM_FLANGE_DEPTH,bBottomFlangeDepth);

   DDX_CBItemData(pDX,IDC_VARIATION_TYPE,variationType);

   DDX_UnitValueAndTag(pDX, IDC_LEFT_PRISMATIC_LENGTH,  IDC_LEFT_PRISMATIC_LENGTH_UNIT,  VariationLength[pgsTypes::sztLeftPrismatic],  pDisplayUnits->GetSpanLengthUnit() );
   DDX_UnitValueAndTag(pDX, IDC_LEFT_TAPERED_LENGTH,    IDC_LEFT_TAPERED_LENGTH_UNIT,    VariationLength[pgsTypes::sztLeftTapered],    pDisplayUnits->GetSpanLengthUnit() );
   DDX_UnitValueAndTag(pDX, IDC_RIGHT_TAPERED_LENGTH,   IDC_RIGHT_TAPERED_LENGTH_UNIT,   VariationLength[pgsTypes::sztRightTapered],   pDisplayUnits->GetSpanLengthUnit() );
   DDX_UnitValueAndTag(pDX, IDC_RIGHT_PRISMATIC_LENGTH, IDC_RIGHT_PRISMATIC_LENGTH_UNIT, VariationLength[pgsTypes::sztRightPrismatic], pDisplayUnits->GetSpanLengthUnit() );

   DDX_UnitValueAndTag(pDX, IDC_LEFT_PRISMATIC_HEIGHT,  IDC_LEFT_PRISMATIC_HEIGHT_UNIT,  VariationHeight[pgsTypes::sztLeftPrismatic],  pDisplayUnits->GetComponentDimUnit() );
   DDX_UnitValueAndTag(pDX, IDC_LEFT_TAPERED_HEIGHT,    IDC_LEFT_TAPERED_HEIGHT_UNIT,    VariationHeight[pgsTypes::sztLeftTapered],    pDisplayUnits->GetComponentDimUnit() );
   DDX_UnitValueAndTag(pDX, IDC_RIGHT_TAPERED_HEIGHT,   IDC_RIGHT_TAPERED_HEIGHT_UNIT,   VariationHeight[pgsTypes::sztRightTapered],   pDisplayUnits->GetComponentDimUnit() );
   DDX_UnitValueAndTag(pDX, IDC_RIGHT_PRISMATIC_HEIGHT, IDC_RIGHT_PRISMATIC_HEIGHT_UNIT, VariationHeight[pgsTypes::sztRightPrismatic], pDisplayUnits->GetComponentDimUnit() );

   DDX_UnitValueAndTag(pDX, IDC_LEFT_PRISMATIC_FLANGE_DEPTH,  IDC_LEFT_PRISMATIC_FLANGE_DEPTH_UNIT,  VariationBottomFlangeDepth[pgsTypes::sztLeftPrismatic],  pDisplayUnits->GetComponentDimUnit() );
   DDX_UnitValueAndTag(pDX, IDC_LEFT_TAPERED_FLANGE_DEPTH,    IDC_LEFT_TAPERED_FLANGE_DEPTH_UNIT,    VariationBottomFlangeDepth[pgsTypes::sztLeftTapered],    pDisplayUnits->GetComponentDimUnit() );
   DDX_UnitValueAndTag(pDX, IDC_RIGHT_TAPERED_FLANGE_DEPTH,   IDC_RIGHT_TAPERED_FLANGE_DEPTH_UNIT,   VariationBottomFlangeDepth[pgsTypes::sztRightTapered],   pDisplayUnits->GetComponentDimUnit() );
   DDX_UnitValueAndTag(pDX, IDC_RIGHT_PRISMATIC_FLANGE_DEPTH, IDC_RIGHT_PRISMATIC_FLANGE_DEPTH_UNIT, VariationBottomFlangeDepth[pgsTypes::sztRightPrismatic], pDisplayUnits->GetComponentDimUnit() );

   DDX_UnitValueAndTag(pDX, IDC_LEFT_END_BLOCK_LENGTH,     IDC_LEFT_END_BLOCK_LENGTH_UNIT,     pSegment->EndBlockLength[pgsTypes::metStart],           pDisplayUnits->GetSpanLengthUnit() );
   DDX_UnitValueAndTag(pDX, IDC_LEFT_END_BLOCK_TRANSITION, IDC_LEFT_END_BLOCK_TRANSITION_UNIT, pSegment->EndBlockTransitionLength[pgsTypes::metStart], pDisplayUnits->GetSpanLengthUnit() );
   DDX_UnitValueAndTag(pDX, IDC_LEFT_END_BLOCK_WIDTH,      IDC_LEFT_END_BLOCK_WIDTH_UNIT,      pSegment->EndBlockWidth[pgsTypes::metStart],            pDisplayUnits->GetComponentDimUnit() );

   DDX_UnitValueAndTag(pDX, IDC_RIGHT_END_BLOCK_LENGTH,     IDC_RIGHT_END_BLOCK_LENGTH_UNIT,     pSegment->EndBlockLength[pgsTypes::metEnd],           pDisplayUnits->GetSpanLengthUnit() );
   DDX_UnitValueAndTag(pDX, IDC_RIGHT_END_BLOCK_TRANSITION, IDC_RIGHT_END_BLOCK_TRANSITION_UNIT, pSegment->EndBlockTransitionLength[pgsTypes::metEnd], pDisplayUnits->GetSpanLengthUnit() );
   DDX_UnitValueAndTag(pDX, IDC_RIGHT_END_BLOCK_WIDTH,      IDC_RIGHT_END_BLOCK_WIDTH_UNIT,      pSegment->EndBlockWidth[pgsTypes::metEnd],            pDisplayUnits->GetComponentDimUnit() );

   DDX_UnitValueAndTag(pDX, IDC_WEB_THICKENING_WIDTH,      IDC_WEB_THICKENING_WIDTH_UNIT,      pSegment->WebThickeningWidth,            pDisplayUnits->GetComponentDimUnit() );
   DDV_UnitValueZeroOrMore(pDX, IDC_WEB_THICKENING_WIDTH, pSegment->WebThickeningWidth, pDisplayUnits->GetComponentDimUnit());
   DDX_UnitValueAndTag(pDX, IDC_WEB_THICKENING_LENGTH,     IDC_WEB_THICKENING_LENGTH_UNIT,     pSegment->WebThickeningLength,           pDisplayUnits->GetSpanLengthUnit() );
   DDV_UnitValueZeroOrMore(pDX, IDC_WEB_THICKENING_LENGTH, pSegment->WebThickeningLength, pDisplayUnits->GetSpanLengthUnit());
   DDX_UnitValueAndTag(pDX, IDC_WEB_THICKENING_TRANSITION, IDC_WEB_THICKENING_TRANSITION_UNIT, pSegment->WebThickeningTransitionLength, pDisplayUnits->GetSpanLengthUnit() );
   DDV_UnitValueZeroOrMore(pDX, IDC_WEB_THICKENING_TRANSITION, pSegment->WebThickeningTransitionLength, pDisplayUnits->GetSpanLengthUnit());

   if ( pDX->m_bSaveAndValidate )
   {
      pSegment->SetVariationType(variationType);
      pSegment->EnableVariableBottomFlangeDepth(bBottomFlangeDepth);
      for ( int i = 0; i < 4; i++ )
      {
         pSegment->SetVariationParameters(pgsTypes::SegmentZoneType(i),VariationLength[i],VariationHeight[i],VariationBottomFlangeDepth[i]);
      }
   }

   Float64 segment_length = GetSegmentLength();
   if (pDX->m_bSaveAndValidate && !pSegment->AreSegmentVariationsValid(segment_length))
   {
      AfxMessageBox(_T("Segment length parameters exceed the overall length of the segment."), MB_OK);
      pDX->Fail();
   }

   if (pDX->m_bSaveAndValidate && !pSegment->AreEndBlocksValid(segment_length))
   {
      AfxMessageBox(_T("End block parameters exceed the overall length of the segment."), MB_OK);
      pDX->Fail();
   }

   if (pDX->m_bSaveAndValidate && (!IsZero(pSegment->WebThickeningLength) || !IsZero(pSegment->WebThickeningTransitionLength) || !IsZero(pSegment->WebThickeningWidth)))
   {
      GET_IFACE2(pBroker, IBridge, pBridge);
      const CSegmentKey& segmentKey = pParent->m_SegmentKey;
      // Find the interior pier's segment-coordinate location so we can validate
      // that the thickening zone fits within the closer half of the segment.
      Float64 Xpier = PGS::Beams::GetWebThickeningPierLocation(pBridge, segmentKey, segment_length); // less than zero: no pier found
      Float64 minDistToPierEnd = Xpier < 0.0 ? segment_length : Min(Xpier, segment_length - Xpier);

      if (!pSegment->AreWebThickeningParamsValid(minDistToPierEnd))
      {
         AfxMessageBox(_T("Web thickening extent exceeds the distance from the pier to the nearer end of the segment."), MB_OK);
         pDX->Fail();
      }

      if (pSegment->HasWebThickeningEndBlockOverlap(segment_length, Xpier))
      {
         AfxMessageBox(_T("Web thickening zone overlaps the end block zone. Reduce the thickening length, transition length, or end block length."), MB_OK);
         pDX->Fail();
      }

      // Validate that the entered total web width exceeds the nominal (library) web width.
      // Query web width just past the end block zone, where both end blocks and web thickening are zero.
      Float64 ebEnd = pSegment->EndBlockLength[pgsTypes::metStart] + pSegment->EndBlockTransitionLength[pgsTypes::metStart];
      Float64 Xs_nominal = ebEnd + 1.0e-3;
      if (Xs_nominal < segment_length)
      {
         GET_IFACE2(pBroker, IGirder, pGirder);
         const CSegmentKey& segmentKey = pParent->m_SegmentKey;
         pgsPointOfInterest poiTest(segmentKey, Xs_nominal);
         Float64 nominalT = pGirder->GetMinWebWidth(poiTest);
         if (pSegment->WebThickeningWidth <= nominalT)
         {
            AfxMessageBox(_T("Web thickening web width at pier must exceed the nominal (library) web width."), MB_OK);
            pDX->PrepareCtrl(IDC_WEB_THICKENING_WIDTH);
            pDX->Fail();
         }
      }
   }

   // no precamber in spliced girder segments
   //DDX_UnitValueAndTag(pDX, IDC_PRECAMBER, IDC_PRECAMBER_UNIT, pSegment->Precamber, pDisplayUnits->GetComponentDimUnit());
   pSegment->Precamber = 0.0;

   // concrete material
   ExchangeConcreteData(pDX);

   DDX_UnitValueAndTag( pDX, IDC_FCI, IDC_FCI_UNIT, pSegment->Material.Concrete.Fci, pDisplayUnits->GetStressUnit() );
   // Validation: 0 < f'ci <= f'c   
   DDV_UnitValueLimitOrLess( pDX, IDC_FCI, pSegment->Material.Concrete.Fci,  pSegment->Material.Concrete.Fc, pDisplayUnits->GetStressUnit() );

   if ( !pDX->m_bSaveAndValidate )
   {
      CString strMeasure;
      if ( pSegment->GetPrevSegment() == nullptr && pSegment->GetNextSegment() == nullptr )
      {
         strMeasure = _T("Measured between end faces of segment");
      }
      else if ( pSegment->GetPrevSegment() == nullptr )
      {
         strMeasure = _T("Measured from start face of segment to CL Closure Joint");
      }
      else if ( pSegment->GetNextSegment() == nullptr )
      {
         strMeasure = _T("Measured from CL Closure Joint to end face of segment");
      }
      else
      {
         strMeasure = _T("Measured between CL Closure Joints");
      }
      CString strSegmentLength;
      strSegmentLength.Format(_T("Segment Layout Length: %s\n%s"),FormatDimension(segment_length,pDisplayUnits->GetSpanLengthUnit(),true),strMeasure );
      DDX_Text(pDX,IDC_SEGMENT_LENGTH,strSegmentLength);
   }

   if (pDX->m_bSaveAndValidate)
   {
      UpdateHaunchAndCamberData(pDX);
   }
   else
   {
      UpdateHaunchAndCamberControls();
   }
}

BEGIN_MESSAGE_MAP(CGirderSegmentGeneralPage, CPropertyPage)
   ON_BN_CLICKED(IDC_MOD_ECI, OnUserEci)
   ON_BN_CLICKED(IDC_MOD_EC, OnUserEc)
	ON_EN_CHANGE(IDC_FCI, OnChangeFci)
	ON_EN_CHANGE(IDC_GIRDER_FC, OnChangeFc)
	ON_EN_CHANGE(IDC_ECI, OnChangeEci)
	ON_EN_CHANGE(IDC_EC, OnChangeEc)
	ON_BN_CLICKED(IDC_MORE, OnMoreConcreteProperties)
   ON_NOTIFY_EX(TTN_NEEDTEXT,0,OnToolTipNotify)
   ON_CBN_SELCHANGE(IDC_VARIATION_TYPE, &CGirderSegmentGeneralPage::OnVariationTypeChanged)
   ON_EN_CHANGE(IDC_LEFT_PRISMATIC_LENGTH, &CGirderSegmentGeneralPage::OnSegmentChanged)
   ON_EN_CHANGE(IDC_LEFT_PRISMATIC_HEIGHT, &CGirderSegmentGeneralPage::OnSegmentChanged)
   ON_EN_CHANGE(IDC_LEFT_PRISMATIC_FLANGE_DEPTH, &CGirderSegmentGeneralPage::OnSegmentChanged)
   ON_EN_CHANGE(IDC_LEFT_TAPERED_LENGTH, &CGirderSegmentGeneralPage::OnSegmentChanged)
   ON_EN_CHANGE(IDC_LEFT_TAPERED_HEIGHT, &CGirderSegmentGeneralPage::OnSegmentChanged)
   ON_EN_CHANGE(IDC_LEFT_TAPERED_FLANGE_DEPTH, &CGirderSegmentGeneralPage::OnSegmentChanged)
   ON_EN_CHANGE(IDC_RIGHT_TAPERED_LENGTH, &CGirderSegmentGeneralPage::OnSegmentChanged)
   ON_EN_CHANGE(IDC_RIGHT_TAPERED_HEIGHT, &CGirderSegmentGeneralPage::OnSegmentChanged)
   ON_EN_CHANGE(IDC_RIGHT_TAPERED_FLANGE_DEPTH, &CGirderSegmentGeneralPage::OnSegmentChanged)
   ON_EN_CHANGE(IDC_RIGHT_PRISMATIC_LENGTH, &CGirderSegmentGeneralPage::OnSegmentChanged)
   ON_EN_CHANGE(IDC_RIGHT_PRISMATIC_HEIGHT, &CGirderSegmentGeneralPage::OnSegmentChanged)
   ON_EN_CHANGE(IDC_RIGHT_PRISMATIC_FLANGE_DEPTH, &CGirderSegmentGeneralPage::OnSegmentChanged)
   ON_CBN_SELCHANGE(IDC_CONSTRUCTION_EVENT, OnConstructionEventChanged)
   ON_CBN_DROPDOWN(IDC_CONSTRUCTION_EVENT, OnConstructionEventChanging)
   ON_CBN_SELCHANGE(IDC_ERECTION_EVENT, OnErectionEventChanged)
   ON_CBN_DROPDOWN(IDC_ERECTION_EVENT, OnErectionEventChanging)
   ON_BN_CLICKED(IDC_FC1, &CGirderSegmentGeneralPage::OnConcreteStrength)
   ON_BN_CLICKED(IDC_FC2, &CGirderSegmentGeneralPage::OnConcreteStrength)
   ON_BN_CLICKED(IDC_BOTTOM_FLANGE_DEPTH, &CGirderSegmentGeneralPage::OnBnClickedBottomFlangeDepth)
   ON_COMMAND(ID_HELP, &CGirderSegmentGeneralPage::OnHelp)
END_MESSAGE_MAP()


// CGirderSegmentGeneralPage message handlers
BOOL CGirderSegmentGeneralPage::OnInitDialog() 
{
   
   auto pBroker = EAFGetBroker();

   GET_IFACE2_NOCHECK(pBroker, IEAFDisplayUnits, pDisplayUnits);

   GET_IFACE2(pBroker, ISpecification, pSpec);
   std::_tstring strSpecName = pSpec->GetSpecification();
   GET_IFACE2(pBroker, ILibrary, pLib);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry(strSpecName.c_str());
   const auto& prestress_loss_criteria = pSpecEntry->GetPrestressLossCriteria();
   m_LossMethod = prestress_loss_criteria.LossMethod;
   m_TimeDependentModel = prestress_loss_criteria.TimeDependentConcreteModel;

   m_ctrlDrawSegment.SubclassDlgItem(IDC_DRAW_SEGMENT, this);
   m_ctrlDrawSegment.CustomInit(this);

   FillVariationTypeComboBox();
   FillEventList();

   CPropertyPage::OnInitDialog();

   InitBottomFlangeDepthControls();
   InitEndBlockControls();
   InitWebThickeningControls();

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   EventIDType constructionEventID = pParent->m_TimelineMgr.GetSegmentConstructionEventID(pParent->m_SegmentID);
   m_AgeAtRelease = pParent->m_TimelineMgr.GetEventByID(constructionEventID)->GetConstructSegmentsActivity().GetTotalCuringDuration();

   EventIDType erectionEventID = pParent->m_TimelineMgr.GetSegmentErectionEventID(pParent->m_SegmentID);

   // initialize the event combo boxes
   CDataExchange dx(this,FALSE);
   DDX_CBItemData(&dx,IDC_CONSTRUCTION_EVENT,constructionEventID);
   DDX_CBItemData(&dx,IDC_ERECTION_EVENT,erectionEventID);

   if ( m_strUserEc == _T("") )
   {
      m_ctrlEc.GetWindowText(m_strUserEc);
   }
	
   if ( m_strUserEci == _T("") )
   {
      m_ctrlEci.GetWindowText(m_strUserEci);
   }

   CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);
   if ( pSegment->Material.Concrete.bBasePropertiesOnInitialValues )
   {
      OnChangeFci();
   }
   else
   {
      OnChangeFc();
   }

   UpdateConcreteControls(true);

   EnableToolTips(TRUE);

	return TRUE;  // return TRUE unless you set the focus to a control
	              // EXCEPTION: OCX Property Pages should return FALSE
}

void CGirderSegmentGeneralPage::ExchangeConcreteData(CDataExchange* pDX)
{
   
   auto pBroker = EAFGetBroker();
   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);

   int value;
   if ( !pDX->m_bSaveAndValidate )
   {
      value = pSegment->Material.Concrete.bBasePropertiesOnInitialValues ? 0 : 1;
   }
   DDX_Radio(pDX,IDC_FC1,value);
   if ( pDX->m_bSaveAndValidate )
   {
      pSegment->Material.Concrete.bBasePropertiesOnInitialValues = (value == 0 ? true : false);
   }

   DDX_UnitValueAndTag( pDX, IDC_FCI,  IDC_FCI_UNIT,   pSegment->Material.Concrete.Fci , pDisplayUnits->GetStressUnit() );
   DDV_UnitValueGreaterThanZero( pDX, IDC_FCI,pSegment->Material.Concrete.Fci, pDisplayUnits->GetStressUnit() );

   DDX_UnitValueAndTag( pDX, IDC_GIRDER_FC,  IDC_GIRDER_FC_UNIT,   pSegment->Material.Concrete.Fc , pDisplayUnits->GetStressUnit() );
   DDV_UnitValueGreaterThanZero( pDX, IDC_GIRDER_FC,pSegment->Material.Concrete.Fc, pDisplayUnits->GetStressUnit() );

   DDX_Check_Bool(pDX, IDC_MOD_ECI, pSegment->Material.Concrete.bUserEci);
   DDX_UnitValueAndTag( pDX, IDC_ECI,  IDC_ECI_UNIT,   pSegment->Material.Concrete.Eci , pDisplayUnits->GetModEUnit() );
   DDV_UnitValueGreaterThanZero( pDX, IDC_ECI,pSegment->Material.Concrete.Eci, pDisplayUnits->GetModEUnit() );

   DDX_Check_Bool(pDX, IDC_MOD_EC,  pSegment->Material.Concrete.bUserEc);
   DDX_UnitValueAndTag( pDX, IDC_EC,  IDC_EC_UNIT, pSegment->Material.Concrete.Ec , pDisplayUnits->GetModEUnit() );
   DDV_UnitValueGreaterThanZero( pDX, IDC_EC, pSegment->Material.Concrete.Ec, pDisplayUnits->GetModEUnit() );

   if ( pDX->m_bSaveAndValidate && m_ctrlEcCheck.GetCheck() == 1 )
   {
      m_ctrlEc.GetWindowText(m_strUserEc);
   }

   if ( pDX->m_bSaveAndValidate && m_ctrlEciCheck.GetCheck() == 1 )
   {
      m_ctrlEci.GetWindowText(m_strUserEci);
   }
}

void CGirderSegmentGeneralPage::FillVariationTypeComboBox()
{
   CComboBox* pCB = (CComboBox*)GetDlgItem(IDC_VARIATION_TYPE);

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();

   // get the segment variations... we need to use the version of GetSupportedSegmentVariations that takes
   // a library entry because the girder type may have been changed during other editing operations
   // the girder library entry held by pParent->m_Girder may not be consistent with the selected girder name.
   
   auto pBroker = EAFGetBroker();
   GET_IFACE2(pBroker,ILibrary,pLib);
   const GirderLibraryEntry* pGirderLibEntry = pLib->GetGirderEntry(pParent->m_Girder.GetGirderName());
   std::vector<pgsTypes::SegmentVariationType> segmentVariations(pParent->m_Girder.GetSupportedSegmentVariations(pGirderLibEntry));

   std::vector<pgsTypes::SegmentVariationType>::iterator iter(segmentVariations.begin());
   std::vector<pgsTypes::SegmentVariationType>::iterator end(segmentVariations.end());

   for ( ; iter != end; iter++ )
   {
      pgsTypes::SegmentVariationType variationType = *iter;
      int idx;
      switch(variationType)
      {
      case pgsTypes::svtNone:
         idx = pCB->AddString(_T("None"));
         break;

      case pgsTypes::svtLinear:
         idx = pCB->AddString(_T("Linear"));
         break;

      case pgsTypes::svtParabolic:
         idx = pCB->AddString(_T("Parabolic"));
         break;

      case pgsTypes::svtDoubleLinear:
         idx = pCB->AddString(_T("Double Linear"));
         break;

      case pgsTypes::svtDoubleParabolic:
         idx = pCB->AddString(_T("Double Parabolic"));
         break;

      default:
         ATLASSERT(false); // should never get here
      }

      pCB->SetItemData(idx,(DWORD_PTR)variationType);
   }
}

void CGirderSegmentGeneralPage::OnUserEci()
{
   BOOL bEnable = ((CButton*)GetDlgItem(IDC_MOD_ECI))->GetCheck();
   GetDlgItem(IDC_ECI)->EnableWindow(bEnable);
   GetDlgItem(IDC_ECI_UNIT)->EnableWindow(bEnable);

   if (bEnable==FALSE)
   {
      m_ctrlEci.GetWindowText(m_strUserEci);
      UpdateEci();
   }
   else
   {
      m_ctrlEci.SetWindowText(m_strUserEci);
   }

   UpdateEc();
}

void CGirderSegmentGeneralPage::OnUserEc()
{
   BOOL bEnable = ((CButton*)GetDlgItem(IDC_MOD_EC))->GetCheck();
   GetDlgItem(IDC_EC)->EnableWindow(bEnable);
   GetDlgItem(IDC_EC_UNIT)->EnableWindow(bEnable);

   if (bEnable==FALSE)
   {
      m_ctrlEc.GetWindowText(m_strUserEc);
      UpdateEc();
   }
   else
   {
      m_ctrlEc.SetWindowText(m_strUserEc); 
   }

   UpdateEci();
}

void CGirderSegmentGeneralPage::OnChangeFci() 
{
   UpdateEci();
   UpdateFc();
   UpdateEc();
}

void CGirderSegmentGeneralPage::OnChangeFc() 
{
   UpdateEc();
   UpdateFci();
   UpdateEci();
}

void CGirderSegmentGeneralPage::OnChangeEc()
{
   if (m_ctrlEcCheck.GetCheck() == TRUE) // checked
   {
      UpdateEci();
   }
}

void CGirderSegmentGeneralPage::OnChangeEci()
{
   if (m_ctrlEciCheck.GetCheck() == TRUE) // checked
   {
      UpdateEc();
   }
}

void CGirderSegmentGeneralPage::UpdateEci()
{
   // update modulus
   int i = GetCheckedRadioButton(IDC_FC1,IDC_FC2);
   int method = 0;

   if ( i == IDC_FC2 )
   {
      // concrete model is based on f'c
      if ( m_ctrlEcCheck.GetCheck() == TRUE )
      {
         // Ec box is checked... user has input a value for Ec
         // Eci is based on user value for Ec not f'ci
         method = 0;
      }
      else
      {
         // Ec box is not checked... Ec is computed from f'c, compute Eci from f'ci
         method = 1;
      }
   }
   else
   {
      if ( m_ctrlEciCheck.GetCheck() == FALSE )// not checked
      {
         method = 1;
      }
      else
      {
         method = -1; // don't compute... it has user input
      }
   }

   if ( method == 0 )
   {
      // Eci is based on the user input value of Ec and not f'ci
      
      auto pBroker = EAFGetBroker();
      GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

      CString strEc;
      m_ctrlEc.GetWindowText(strEc);
      Float64 Ec;
      WBFL::System::Tokenizer::ParseDouble(strEc,&Ec);
      Ec = WBFL::Units::ConvertToSysUnits(Ec,pDisplayUnits->GetModEUnit().UnitOfMeasure);

      CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
      CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);

      Float64 Eci;
      if ( m_TimeDependentModel == PrestressLossCriteria::TimeDependentConcreteModelType::AASHTO || m_TimeDependentModel == PrestressLossCriteria::TimeDependentConcreteModelType::ACI209 )
      {
         WBFL::Materials::ACI209Concrete concrete;
         concrete.UserEc28(true);
         concrete.SetEc28(Ec);
         concrete.SetA(pSegment->Material.Concrete.A);
         concrete.SetBeta(pSegment->Material.Concrete.B);
         concrete.SetTimeAtCasting(0);
         concrete.SetFc28(pSegment->Material.Concrete.Fc);
         concrete.SetStrengthDensity(pSegment->Material.Concrete.StrengthDensity);
         Eci = concrete.GetEc(m_AgeAtRelease);
      }
      else
      {
         ATLASSERT(m_TimeDependentModel == PrestressLossCriteria::TimeDependentConcreteModelType::CEBFIP);
         WBFL::Materials::CEBFIPConcrete concrete;
         concrete.UserEc28(true);
         concrete.SetEc28(Ec);
         concrete.SetTimeAtCasting(0);
         concrete.SetFc28(pSegment->Material.Concrete.Fc);
         concrete.SetStrengthDensity(pSegment->Material.Concrete.StrengthDensity);
         concrete.SetS(pSegment->Material.Concrete.S);
         concrete.SetBetaSc(pSegment->Material.Concrete.BetaSc);
         Eci = concrete.GetEc(m_AgeAtRelease);
      }

      CString strEci;
      strEci.Format(_T("%s"),FormatDimension(Eci,pDisplayUnits->GetModEUnit(),false));
      m_ctrlEci.SetWindowText(strEci);
   }
   else if ( method == 1 )
   {
      CString strFci, strDensity, strK1, strK2;
      m_ctrlFci.GetWindowText(strFci);

      
      auto pBroker = EAFGetBroker();
      GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

      CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
      CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);

      strDensity.Format(_T("%s"),FormatDimension(pSegment->Material.Concrete.StrengthDensity,pDisplayUnits->GetDensityUnit(),false));
      strK1.Format(_T("%f"),pSegment->Material.Concrete.EcK1);
      strK2.Format(_T("%f"),pSegment->Material.Concrete.EcK2);

      CString strEci = CConcreteDetailsDlg::UpdateEc(pSegment->Material.Concrete.Type,strFci,strDensity,strK1,strK2);
      m_ctrlEci.SetWindowText(strEci);
   }
}

void CGirderSegmentGeneralPage::UpdateEc()
{
   // update modulus
   int i = GetCheckedRadioButton(IDC_FC1,IDC_FC2);
   int method = 0;

   if ( i == IDC_FC1 )
   {
      // concrete model is based on f'ci
      if ( m_ctrlEciCheck.GetCheck() == TRUE )
      {
         // Eci box is checked... user has input a value for Eci
         // Ec is based on the user input value of Eci and not f'c
         method = 0;
      }
      else
      {
         // Eci box is not checked... Eci is computed from f'ci, compute Ec from f'c
         method = 1;
      }
   }
   else
   {
      if (m_ctrlEcCheck.GetCheck() == FALSE) // not checked
      {
         method = 1;
      }
      else
      {
         method = -1; // don't compute.... it is user input
      }
   }

   if ( method == 0 )
   {
      // Ec is based on the user input value of Eci and not f'c
      
      auto pBroker = EAFGetBroker();
      GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

      CString strEci;
      m_ctrlEci.GetWindowText(strEci);
      Float64 Eci;
      WBFL::System::Tokenizer::ParseDouble(strEci,&Eci);
      Eci = WBFL::Units::ConvertToSysUnits(Eci,pDisplayUnits->GetModEUnit().UnitOfMeasure);

      CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
      CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);

      Float64 Ec;
      if ( m_TimeDependentModel == PrestressLossCriteria::TimeDependentConcreteModelType::AASHTO || m_TimeDependentModel == PrestressLossCriteria::TimeDependentConcreteModelType::ACI209 )
      {
         // Also for the AASHTO model. The LRFD doesn't have an equation for this, so LRFDTimeDependentConcrete::ComputeEc28 is the ACI 209 equation
         Ec = WBFL::Materials::ACI209Concrete::ComputeEc28(Eci,m_AgeAtRelease,pSegment->Material.Concrete.A,pSegment->Material.Concrete.B);
      }
      else
      {
         ATLASSERT( m_TimeDependentModel == PrestressLossCriteria::TimeDependentConcreteModelType::CEBFIP );
         Ec = WBFL::Materials::CEBFIPConcrete::ComputeEc28(Eci,m_AgeAtRelease,pSegment->Material.Concrete.S);
      }

      CString strEc;
      strEc.Format(_T("%s"),FormatDimension(Ec,pDisplayUnits->GetModEUnit(),false));
      m_ctrlEc.SetWindowText(strEc);
   }
   else if ( method == 1 )
   {
      // Compute Ec based on f'c
      CString strFc, strDensity, strK1, strK2;
      m_ctrlFc.GetWindowText(strFc);

      
      auto pBroker = EAFGetBroker();
      GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

      CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
      CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);

      strDensity.Format(_T("%s"),FormatDimension(pSegment->Material.Concrete.StrengthDensity,pDisplayUnits->GetDensityUnit(),false));
      strK1.Format(_T("%f"),pSegment->Material.Concrete.EcK1);
      strK2.Format(_T("%f"),pSegment->Material.Concrete.EcK2);

      CString strEc = CConcreteDetailsDlg::UpdateEc(pSegment->Material.Concrete.Type,strFc,strDensity,strK1,strK2);
      m_ctrlEc.SetWindowText(strEc);
   }
}

void CGirderSegmentGeneralPage::UpdateFc()
{
   int i = GetCheckedRadioButton(IDC_FC1,IDC_FC2);
   if ( i == IDC_FC1 )
   {
      // concrete model is based on f'ci... compute f'c
      // Get f'ci from edit control
      CString strFci;
      m_ctrlFci.GetWindowText(strFci);

      
      auto pBroker = EAFGetBroker();
      GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

      Float64 fci;
      WBFL::System::Tokenizer::ParseDouble(strFci, &fci);
      fci = WBFL::Units::ConvertToSysUnits(fci,pDisplayUnits->GetStressUnit().UnitOfMeasure);

      CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
      CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);
      Float64 fc;

      if ( m_TimeDependentModel == PrestressLossCriteria::TimeDependentConcreteModelType::AASHTO || m_TimeDependentModel == PrestressLossCriteria::TimeDependentConcreteModelType::ACI209 )
      {
         fc = WBFL::Materials::ACI209Concrete::ComputeFc28(fci,m_AgeAtRelease,pSegment->Material.Concrete.A,pSegment->Material.Concrete.B);
      }
      else
      {
         ATLASSERT(m_TimeDependentModel == PrestressLossCriteria::TimeDependentConcreteModelType::CEBFIP);
         fc = WBFL::Materials::CEBFIPConcrete::ComputeFc28(fci,m_AgeAtRelease,pSegment->Material.Concrete.S);
      }

      CString strFc;
      strFc.Format(_T("%s"),FormatDimension(fc,pDisplayUnits->GetStressUnit(),false));
      m_ctrlFc.SetWindowText(strFc);
   }
}

void CGirderSegmentGeneralPage::UpdateFci()
{
   int i = GetCheckedRadioButton(IDC_FC1,IDC_FC2);
   if ( i == IDC_FC2 )
   {
      // concrete model is based on f'ci... compute f'c
      // Get f'c from edit control
      CString strFc;
      m_ctrlFc.GetWindowText(strFc);

      
      auto pBroker = EAFGetBroker();
      GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

      Float64 fc;
      WBFL::System::Tokenizer::ParseDouble(strFc, &fc);
      fc = WBFL::Units::ConvertToSysUnits(fc,pDisplayUnits->GetStressUnit().UnitOfMeasure);

      CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
      CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);

      Float64 fci;
      if ( m_TimeDependentModel == PrestressLossCriteria::TimeDependentConcreteModelType::AASHTO || m_TimeDependentModel == PrestressLossCriteria::TimeDependentConcreteModelType::ACI209 )
      {
         WBFL::Materials::ACI209Concrete concrete;
         concrete.SetTimeAtCasting(0);
         concrete.SetFc28(fc);
         concrete.SetA(pSegment->Material.Concrete.A);
         concrete.SetBeta(pSegment->Material.Concrete.B);
         fci = concrete.GetFc(m_AgeAtRelease);
      }
      else
      {
         ATLASSERT(m_TimeDependentModel == PrestressLossCriteria::TimeDependentConcreteModelType::CEBFIP);
         WBFL::Materials::CEBFIPConcrete concrete;
         concrete.SetTimeAtCasting(0);
         concrete.SetFc28(fc);
         concrete.SetS(pSegment->Material.Concrete.S);
         concrete.SetBetaSc(pSegment->Material.Concrete.BetaSc);
         fci = concrete.GetFc(m_AgeAtRelease);
      }

      CString strFci;
      strFci.Format(_T("%s"),FormatDimension(fci,pDisplayUnits->GetStressUnit(),false));
      m_ctrlFci.SetWindowText(strFci);
   }
}

void CGirderSegmentGeneralPage::OnMoreConcreteProperties() 
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   int i = GetCheckedRadioButton(IDC_FC1,IDC_FC2);
   bool bFinalProperties = (i == IDC_FC2 ? true : false);

   CConcreteDetailsDlg dlg(bFinalProperties,false/*no UHPC for spliced girders*/);

   CDataExchange dx(this,TRUE);
   ExchangeConcreteData(&dx);

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);

   dlg.m_fci  = pSegment->Material.Concrete.Fci;
   dlg.m_fc28 = pSegment->Material.Concrete.Fc;
   dlg.m_Eci  = pSegment->Material.Concrete.Eci;
   dlg.m_Ec28 = pSegment->Material.Concrete.Ec;
   dlg.m_bUserEci  = pSegment->Material.Concrete.bUserEci;
   dlg.m_bUserEc28 = pSegment->Material.Concrete.bUserEc;
   dlg.m_TimeAtInitialStrength = WBFL::Units::ConvertToSysUnits(m_AgeAtRelease,WBFL::Units::Measure::Day);

   dlg.m_General.m_Type        = pSegment->Material.Concrete.Type;
   dlg.m_General.m_AggSize     = pSegment->Material.Concrete.MaxAggregateSize;
   dlg.m_General.m_Ds          = pSegment->Material.Concrete.StrengthDensity;
   dlg.m_General.m_Dw          = pSegment->Material.Concrete.WeightDensity;

   dlg.m_AASHTO.m_EccK1       = pSegment->Material.Concrete.EcK1;
   dlg.m_AASHTO.m_EccK2       = pSegment->Material.Concrete.EcK2;
   dlg.m_AASHTO.m_CreepK1     = pSegment->Material.Concrete.CreepK1;
   dlg.m_AASHTO.m_CreepK2     = pSegment->Material.Concrete.CreepK2;
   dlg.m_AASHTO.m_ShrinkageK1 = pSegment->Material.Concrete.ShrinkageK1;
   dlg.m_AASHTO.m_ShrinkageK2 = pSegment->Material.Concrete.ShrinkageK2;
   dlg.m_AASHTO.m_bHasFct     = pSegment->Material.Concrete.bHasFct;
   dlg.m_AASHTO.m_Fct         = pSegment->Material.Concrete.Fct;

   dlg.m_ACI.m_bUserParameters = pSegment->Material.Concrete.bACIUserParameters;
   dlg.m_ACI.m_A               = pSegment->Material.Concrete.A;
   dlg.m_ACI.m_B               = pSegment->Material.Concrete.B;
   dlg.m_ACI.m_FitAge = pSegment->Material.Concrete.ACIFitAge;
   dlg.m_ACI.m_CureMethod      = pSegment->Material.Concrete.CureMethod;
   dlg.m_ACI.m_CementType      = pSegment->Material.Concrete.ACI209CementType;

   dlg.m_CEBFIP.m_bUserParameters = pSegment->Material.Concrete.bCEBFIPUserParameters;
   dlg.m_CEBFIP.m_S               = pSegment->Material.Concrete.S;
   dlg.m_CEBFIP.m_FitAge = pSegment->Material.Concrete.CEBFIPFitAge;
   dlg.m_CEBFIP.m_BetaSc          = pSegment->Material.Concrete.BetaSc;
   dlg.m_CEBFIP.m_CementType      = pSegment->Material.Concrete.CEBFIPCementType;

   // Placeholder for PCI_UHPC and UHPC
   //dlg.m_PCIUHPC.m_ffc = pSegment->Material.Concrete.Ffc;
   //dlg.m_PCIUHPC.m_frr = pSegment->Material.Concrete.Frr;
   //dlg.m_PCIUHPC.m_FiberLength = pSegment->Material.Concrete.FiberLength;
   //dlg.m_PCIUHPC.m_AutogenousShrinkage = pSegment->Material.Concrete.AutogenousShrinkage;
   //dlg.m_PCIUHPC.m_bPCTT = pSegment->Material.Concrete.bPCTT;

   //dlg.m_UHPC.m_ftcri = pSegment->Material.Concrete.ftcri;
   //dlg.m_UHPC.m_ftcr = pSegment->Material.Concrete.ftcr;
   //dlg.m_UHPC.m_ftloc = pSegment->Material.Concrete.ftloc;
   //dlg.m_UHPC.m_etloc = pSegment->Material.Concrete.etloc;
   //dlg.m_UHPC.m_alpha_u = pSegment->Material.Concrete.alpha_u;
   //dlg.m_UHPC.m_ecu = pSegment->Material.Concrete.ecu;
   //dlg.m_UHPC.m_bExperimental_ecu = pSegment->Material.Concrete.bExperimental_ecu;
   //dlg.m_UHPC.m_gamma_u = pSegment->Material.Concrete.gamma_u;
   //dlg.m_UHPC.m_FiberLength = pSegment->Material.Concrete.FiberLength;

   dlg.m_General.m_strUserEc  = m_strUserEc;

   if ( dlg.DoModal() == IDOK )
   {
      pSegment->Material.Concrete.Fci = dlg.m_fci;
      pSegment->Material.Concrete.Fc  = dlg.m_fc28;
      pSegment->Material.Concrete.Eci = dlg.m_Eci;
      pSegment->Material.Concrete.Ec  = dlg.m_Ec28;
      pSegment->Material.Concrete.bUserEci         = dlg.m_bUserEci;
      pSegment->Material.Concrete.bUserEc          = dlg.m_bUserEc28;

      pSegment->Material.Concrete.Type             = dlg.m_General.m_Type;
      pSegment->Material.Concrete.MaxAggregateSize = dlg.m_General.m_AggSize;
      pSegment->Material.Concrete.StrengthDensity  = dlg.m_General.m_Ds;
      pSegment->Material.Concrete.WeightDensity    = dlg.m_General.m_Dw;

      pSegment->Material.Concrete.EcK1             = dlg.m_AASHTO.m_EccK1;
      pSegment->Material.Concrete.EcK2             = dlg.m_AASHTO.m_EccK2;
      pSegment->Material.Concrete.CreepK1          = dlg.m_AASHTO.m_CreepK1;
      pSegment->Material.Concrete.CreepK2          = dlg.m_AASHTO.m_CreepK2;
      pSegment->Material.Concrete.ShrinkageK1      = dlg.m_AASHTO.m_ShrinkageK1;
      pSegment->Material.Concrete.ShrinkageK2      = dlg.m_AASHTO.m_ShrinkageK2;
      pSegment->Material.Concrete.bHasFct          = dlg.m_AASHTO.m_bHasFct;
      pSegment->Material.Concrete.Fct              = dlg.m_AASHTO.m_Fct;

      pSegment->Material.Concrete.bACIUserParameters = dlg.m_ACI.m_bUserParameters;
      pSegment->Material.Concrete.A                  = dlg.m_ACI.m_A;
      pSegment->Material.Concrete.B                  = dlg.m_ACI.m_B;
      pSegment->Material.Concrete.ACIFitAge = dlg.m_ACI.m_FitAge;
      pSegment->Material.Concrete.CureMethod         = dlg.m_ACI.m_CureMethod;
      pSegment->Material.Concrete.ACI209CementType   = dlg.m_ACI.m_CementType;

      pSegment->Material.Concrete.bCEBFIPUserParameters = dlg.m_CEBFIP.m_bUserParameters;
      pSegment->Material.Concrete.S                     = dlg.m_CEBFIP.m_S;
      pSegment->Material.Concrete.CEBFIPFitAge = dlg.m_CEBFIP.m_FitAge;
      pSegment->Material.Concrete.BetaSc                = dlg.m_CEBFIP.m_BetaSc;
      pSegment->Material.Concrete.CEBFIPCementType      = dlg.m_CEBFIP.m_CementType;

      // Placeholder for PCI_UHPC and UHPC
      //pSegment->Material.Concrete.Ffc = dlg.m_PCIUHPC.m_ffc;
      //pSegment->Material.Concrete.Frr = dlg.m_PCIUHPC.m_frr;
      //pSegment->Material.Concrete.FiberLength = dlg.m_PCIUHPC.m_FiberLength;
      //pSegment->Material.Concrete.AutogenousShrinkage = dlg.m_PCIUHPC.m_AutogenousShrinkage;
      //pSegment->Material.Concrete.bPCTT = dlg.m_PCIUHPC.m_bPCTT;

      //pSegment->Material.Concrete.ftcri = dlg.m_UHPC.m_ftcri;
      //pSegment->Material.Concrete.ftcr = dlg.m_UHPC.m_ftcr;
      //pSegment->Material.Concrete.ftloc = dlg.m_UHPC.m_ftloc;
      //pSegment->Material.Concrete.etloc = dlg.m_UHPC.m_etloc;
      //pSegment->Material.Concrete.alpha_u = dlg.m_UHPC.m_alpha_u;
      //pSegment->Material.Concrete.ecu = dlg.m_UHPC.m_ecu;
      //pSegment->Material.Concrete.bExperimental_ecu = dlg.m_UHPC.m_bExperimental_ecu;
      //pSegment->Material.Concrete.gamma_u = dlg.m_UHPC.m_gamma_u;
      //pSegment->Material.Concrete.FiberLength = dlg.m_UHPC.m_FiberLength;

      m_strUserEc  = dlg.m_General.m_strUserEc;
      m_ctrlEc.SetWindowText(m_strUserEc);

      dx.m_bSaveAndValidate = FALSE;
      ExchangeConcreteData(&dx);

      UpdateFci();
      UpdateFc();
      UpdateEci();
      UpdateEc();

      UpdateConcreteControls(true);
   }
	
}

void CGirderSegmentGeneralPage::UpdateConcreteControls(bool bSkipEcCheckBoxes)
{
   int i = GetCheckedRadioButton(IDC_FC1,IDC_FC2);
   INT idFci[5] = {IDC_FCI,       IDC_FCI_UNIT,       IDC_MOD_ECI, IDC_ECI, IDC_ECI_UNIT};
   INT idFc[5]  = {IDC_GIRDER_FC, IDC_GIRDER_FC_UNIT, IDC_MOD_EC,  IDC_EC,  IDC_EC_UNIT };

   BOOL bEnableFci = (i == IDC_FC1);

   for ( int j = 0; j < 5; j++ )
   {
      GetDlgItem(idFci[j])->EnableWindow(  bEnableFci );
      GetDlgItem(idFc[j] )->EnableWindow( !bEnableFci );
   }

   if ( !bSkipEcCheckBoxes )
   {
      // We only want to do this when the f'ci/f'c radio buttons are checked

      if ( i == IDC_FC1 ) // input based on f'ci
      {
         m_ctrlEciCheck.SetCheck(m_ctrlEcCheck.GetCheck());
         m_ctrlEcCheck.SetCheck(FALSE); // can't check Ec
      }

      if ( i == IDC_FC2 ) // input is based on f'ci
      {
         m_ctrlEcCheck.SetCheck(m_ctrlEciCheck.GetCheck());
         m_ctrlEciCheck.SetCheck(FALSE); // can't check Eci
      }
   }

   BOOL bEnable = m_ctrlEcCheck.GetCheck();
   GetDlgItem(IDC_EC)->EnableWindow(bEnable);
   GetDlgItem(IDC_EC_UNIT)->EnableWindow(bEnable);

   bEnable = m_ctrlEciCheck.GetCheck();
   GetDlgItem(IDC_ECI)->EnableWindow(bEnable);
   GetDlgItem(IDC_ECI_UNIT)->EnableWindow(bEnable);


   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);
   CString strLabel( ConcreteDescription(pSegment->Material.Concrete));
   GetDlgItem(IDC_CONCRETE_TYPE_LABEL)->SetWindowText( strLabel );
}


BOOL CGirderSegmentGeneralPage::OnToolTipNotify(UINT id,NMHDR* pNMHDR, LRESULT* pResult)
{
   TOOLTIPTEXT* pTTT = (TOOLTIPTEXT*)pNMHDR;
   HWND hwndTool = (HWND)pNMHDR->idFrom;
   if ( pTTT->uFlags & TTF_IDISHWND )
   {
      // idFrom is actually HWND of tool
      UINT nID = ::GetDlgCtrlID(hwndTool);
      switch(nID)
      {
      case IDC_MORE:
         UpdateConcreteParametersToolTip();
         break;

      default:
         return FALSE;
      }

      ::SendMessage(pNMHDR->hwndFrom,TTM_SETDELAYTIME,TTDT_AUTOPOP,TOOLTIP_DURATION); // sets the display time to 10 seconds
      ::SendMessage(pNMHDR->hwndFrom,TTM_SETMAXTIPWIDTH,0,TOOLTIP_WIDTH); // makes it a multi-line tooltip
      pTTT->lpszText = m_strTip.GetBuffer();
      pTTT->hinst = nullptr;
      return TRUE;
   }
   return FALSE;
}

void CGirderSegmentGeneralPage::UpdateConcreteParametersToolTip()
{
   
   auto pBroker = EAFGetBroker();

   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);

   const WBFL::Units::DensityData& density = pDisplayUnits->GetDensityUnit();
   const WBFL::Units::LengthData&  aggsize = pDisplayUnits->GetComponentDimUnit();
   const WBFL::Units::StressData&  stress  = pDisplayUnits->GetStressUnit();
   const WBFL::Units::ScalarData&  scalar  = pDisplayUnits->GetScalarFormat();

   CString strTip;
   strTip.Format(_T("%-20s %s\r\n%-20s %s\r\n%-20s %s\r\n%-20s %s"),
      _T("Type"), WBFL::LRFD::ConcreteUtil::GetTypeName((WBFL::Materials::ConcreteType)pSegment->Material.Concrete.Type,true).c_str(),
      _T("Unit Weight"),FormatDimension(pSegment->Material.Concrete.StrengthDensity,density),
      _T("Unit Weight (w/ reinforcement)"),  FormatDimension(pSegment->Material.Concrete.WeightDensity,density),
      _T("Max Aggregate Size"),  FormatDimension(pSegment->Material.Concrete.MaxAggregateSize,aggsize)
      );

   if ( pSegment->Material.Concrete.Type != pgsTypes::Normal && pSegment->Material.Concrete.bHasFct )
   {
      CString strLWC;
      strLWC.Format(_T("\r\n%-20s %s"),
         _T("fct"),FormatDimension(pSegment->Material.Concrete.Fct,stress));

      strTip += strLWC;
   }

   CString strPress(_T("\r\n\r\nPress button to edit"));
   strTip += strPress;

   m_strTip = strTip;
}


void CGirderSegmentGeneralPage::OnVariationTypeChanged()
{
   CComboBox* pCB = (CComboBox*)GetDlgItem(IDC_VARIATION_TYPE);
   int cursel = pCB->GetCurSel();
   pgsTypes::SegmentVariationType variationType = (pgsTypes::SegmentVariationType)pCB->GetItemData(cursel);

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);

   // if the variation type is changing to None, make sure the "default value" for the edit
   // control is the basic height of the segment in display units
   if ( variationType == pgsTypes::svtNone )
   {
      
      auto pBroker = EAFGetBroker();
      GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);
      Float64 value = pSegment->GetBasicSegmentHeight();
      Float64 height = WBFL::Units::ConvertFromSysUnits(value,pDisplayUnits->GetComponentDimUnit().UnitOfMeasure);
      CString strHeight = ::FormatDimension(value,pDisplayUnits->GetComponentDimUnit(),false);
      m_ctrlSectionHeight[pgsTypes::sztLeftPrismatic].SetDefaultValue(height,strHeight);
      m_ctrlSectionHeight[pgsTypes::sztRightPrismatic].SetDefaultValue(height, strHeight);
   }

   UpdateSegmentVariationParameters(variationType);

   pSegment->SetVariationType(variationType);

   m_ctrlDrawSegment.Invalidate();
   m_ctrlDrawSegment.UpdateWindow();
}

std::array<BOOL,4> CGirderSegmentGeneralPage::GetSectionVariationControlState()
{
   CComboBox* pCB = (CComboBox*)GetDlgItem(IDC_VARIATION_TYPE);
   int cursel = pCB->GetCurSel();
   pgsTypes::SegmentVariationType variationType = (pgsTypes::SegmentVariationType)pCB->GetItemData(cursel);
   return GetSectionVariationControlState(variationType);
}

std::array<BOOL,4> CGirderSegmentGeneralPage::GetSectionVariationControlState(pgsTypes::SegmentVariationType variationType)
{
   std::array<BOOL, 4> bEnable;
   if ( variationType == pgsTypes::svtNone )
   {
      bEnable[pgsTypes::sztLeftPrismatic]  = FALSE;
      bEnable[pgsTypes::sztLeftTapered]    = FALSE;
      bEnable[pgsTypes::sztRightTapered]   = FALSE;
      bEnable[pgsTypes::sztRightPrismatic] = FALSE;
   }
   else if (variationType == pgsTypes::svtLinear || variationType == pgsTypes::svtParabolic )
   {
      bEnable[pgsTypes::sztLeftPrismatic]  = TRUE;
      bEnable[pgsTypes::sztLeftTapered]    = FALSE;
      bEnable[pgsTypes::sztRightTapered]   = FALSE;
      bEnable[pgsTypes::sztRightPrismatic] = TRUE;
   }
   else if (variationType == pgsTypes::svtDoubleLinear || variationType == pgsTypes::svtDoubleParabolic )
   {
      bEnable[pgsTypes::sztLeftPrismatic]  = TRUE;
      bEnable[pgsTypes::sztLeftTapered]    = TRUE;
      bEnable[pgsTypes::sztRightTapered]   = TRUE;
      bEnable[pgsTypes::sztRightPrismatic] = TRUE;
   }
   //else if ( variationType == CPrecastSegmentData::General )
   //{
   //   ATLASSERT(false); // not implemented yet
   //   bEnable[pgsTypes::sztLeftPrismatic]  = FALSE;
   //   bEnable[pgsTypes::sztLeftTapered]    = FALSE;
   //   bEnable[pgsTypes::sztRightTapered]   = FALSE;
   //   bEnable[pgsTypes::sztRightPrismatic] = FALSE;
   //}
   else
   {
      ATLASSERT(false); // is there a new type
      bEnable[pgsTypes::sztLeftPrismatic]  = FALSE;
      bEnable[pgsTypes::sztLeftTapered]    = FALSE;
      bEnable[pgsTypes::sztRightTapered]   = FALSE;
      bEnable[pgsTypes::sztRightPrismatic] = FALSE;
   }

   return bEnable;
}

void CGirderSegmentGeneralPage::UpdateSegmentVariationParameters(pgsTypes::SegmentVariationType variationType)
{
   // set state variable to true indicating that the segment parameters are being updated due to a change
   // in the segment variation type. OnSegmentChanged will get called from the CCacheEdit control objects
   // when the Enable/Disabled state of the controls change. This in turn tries to updated the segment
   // geometry and re-draw the graphic on the screen. However, the segment geometry parameters are in
   // an undefined state until this method finishes. m_bUpdatingSegmentVariationParameters is checked
   // in OnSegmentChanged and the function doesn't nothing if m_bUpdatingSegmentVariationParameters is true
   WBFL::System::AutoVariable av(&m_bUpdatingSegmentVariationParameters, true);

   auto bEnable = GetSectionVariationControlState(variationType);

   // if the input is enabled because of the section variation type,
   // show the default value, otherwise the input isn't applicable to
   // this input type and the edit control should be blank when disabled.
   for ( int i = 0; i < 4; i++ )
   {
      m_ctrlSectionLength[i].ShowDefaultWhenDisabled(bEnable[i]);
      m_ctrlSectionHeight[i].ShowDefaultWhenDisabled(bEnable[i]);
      m_ctrlBottomFlangeDepth[i].ShowDefaultWhenDisabled(bEnable[i]);
   }

   // if the variation type is None, then only the prismatic input elements should show the default value
   if ( variationType == pgsTypes::svtNone )
   {
      m_ctrlSectionHeight[pgsTypes::sztLeftPrismatic].ShowDefaultWhenDisabled(TRUE);
      m_ctrlBottomFlangeDepth[pgsTypes::sztLeftPrismatic].ShowDefaultWhenDisabled(TRUE);

      m_ctrlSectionHeight[pgsTypes::sztRightPrismatic].ShowDefaultWhenDisabled(TRUE);
      m_ctrlBottomFlangeDepth[pgsTypes::sztRightPrismatic].ShowDefaultWhenDisabled(TRUE);
   }

   BOOL bBottomFlange = IsDlgButtonChecked(IDC_BOTTOM_FLANGE_DEPTH);

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);
   BOOL bStartDepthFixed = FALSE;
   if ( pSegment->GetPrevSegment() && pSegment->GetPrevSegment()->GetVariationType() == pgsTypes::svtNone )
   {
      bStartDepthFixed = TRUE;
   }

   BOOL bEndDepthFixed = FALSE;
   if ( pSegment->GetNextSegment() && pSegment->GetNextSegment()->GetVariationType() == pgsTypes::svtNone )
   {
      bEndDepthFixed = TRUE;
   }

   GetDlgItem(IDC_BOTTOM_FLANGE_DEPTH)->EnableWindow(variationType == pgsTypes::svtNone ? FALSE : TRUE);

   GetDlgItem(IDC_LEFT_PRISMATIC_LABEL)->EnableWindow(bEnable[pgsTypes::sztLeftPrismatic]);
   m_ctrlSectionLength[pgsTypes::sztLeftPrismatic].EnableWindow(bEnable[pgsTypes::sztLeftPrismatic]);
   GetDlgItem(IDC_LEFT_PRISMATIC_LENGTH_UNIT)->EnableWindow(bEnable[pgsTypes::sztLeftPrismatic]);
   m_ctrlSectionHeight[pgsTypes::sztLeftPrismatic].EnableWindow(bStartDepthFixed ? FALSE : bEnable[pgsTypes::sztLeftPrismatic]);
   GetDlgItem(IDC_LEFT_PRISMATIC_HEIGHT_UNIT)->EnableWindow(bStartDepthFixed ? FALSE : bEnable[pgsTypes::sztLeftPrismatic]);
   m_ctrlBottomFlangeDepth[pgsTypes::sztLeftPrismatic].EnableWindow(bBottomFlange ? bEnable[pgsTypes::sztLeftPrismatic] : FALSE);
   GetDlgItem(IDC_LEFT_PRISMATIC_FLANGE_DEPTH_UNIT)->EnableWindow(bBottomFlange ? bEnable[pgsTypes::sztLeftPrismatic] : FALSE);

   GetDlgItem(IDC_LEFT_TAPERED_LABEL)->EnableWindow(bEnable[pgsTypes::sztLeftTapered]);
   m_ctrlSectionLength[pgsTypes::sztLeftTapered].EnableWindow(bEnable[pgsTypes::sztLeftTapered]);
   GetDlgItem(IDC_LEFT_TAPERED_LENGTH_UNIT)->EnableWindow(bEnable[pgsTypes::sztLeftTapered]);
   m_ctrlSectionHeight[pgsTypes::sztLeftTapered].EnableWindow(bEnable[pgsTypes::sztLeftTapered]);
   GetDlgItem(IDC_LEFT_TAPERED_HEIGHT_UNIT)->EnableWindow(bEnable[pgsTypes::sztLeftTapered]);
   m_ctrlBottomFlangeDepth[pgsTypes::sztLeftTapered].EnableWindow(bBottomFlange ? bEnable[pgsTypes::sztLeftTapered] : FALSE);
   GetDlgItem(IDC_LEFT_TAPERED_FLANGE_DEPTH_UNIT)->EnableWindow(bBottomFlange ? bEnable[pgsTypes::sztLeftTapered] : FALSE);

   GetDlgItem(IDC_RIGHT_TAPERED_LABEL)->EnableWindow(bEnable[pgsTypes::sztRightTapered]);
   m_ctrlSectionLength[pgsTypes::sztRightTapered].EnableWindow(bEnable[pgsTypes::sztRightTapered]);
   GetDlgItem(IDC_RIGHT_TAPERED_LENGTH_UNIT)->EnableWindow(bEnable[pgsTypes::sztRightTapered]);
   m_ctrlSectionHeight[pgsTypes::sztRightTapered].EnableWindow(bEnable[pgsTypes::sztRightTapered]);
   GetDlgItem(IDC_RIGHT_TAPERED_HEIGHT_UNIT)->EnableWindow(bEnable[pgsTypes::sztRightTapered]);
   m_ctrlBottomFlangeDepth[pgsTypes::sztRightTapered].EnableWindow(bBottomFlange ? bEnable[pgsTypes::sztRightTapered] : FALSE);
   GetDlgItem(IDC_RIGHT_TAPERED_FLANGE_DEPTH_UNIT)->EnableWindow(bBottomFlange ? bEnable[pgsTypes::sztRightTapered] : FALSE);

   GetDlgItem(IDC_RIGHT_PRISMATIC_LABEL)->EnableWindow(bEnable[pgsTypes::sztRightPrismatic]);
   m_ctrlSectionLength[pgsTypes::sztRightPrismatic].EnableWindow(bEnable[pgsTypes::sztRightPrismatic]);
   GetDlgItem(IDC_RIGHT_PRISMATIC_LENGTH_UNIT)->EnableWindow(bEnable[pgsTypes::sztRightPrismatic]);
   m_ctrlSectionHeight[pgsTypes::sztRightPrismatic].EnableWindow(bEndDepthFixed ? FALSE : bEnable[pgsTypes::sztRightPrismatic]);
   GetDlgItem(IDC_RIGHT_PRISMATIC_HEIGHT_UNIT)->EnableWindow(bEndDepthFixed ? FALSE : bEnable[pgsTypes::sztRightPrismatic]);
   m_ctrlBottomFlangeDepth[pgsTypes::sztRightPrismatic].EnableWindow(bBottomFlange ? bEnable[pgsTypes::sztRightPrismatic] : FALSE);
   GetDlgItem(IDC_RIGHT_PRISMATIC_FLANGE_DEPTH_UNIT)->EnableWindow(bBottomFlange ? bEnable[pgsTypes::sztRightPrismatic] : FALSE);
}

Float64 CGirderSegmentGeneralPage::GetBottomFlangeDepth(pgsTypes::SegmentZoneType segZone)
{
   
   auto pBroker = EAFGetBroker();
   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   pgsTypes::SegmentVariationType variationType = GetSegmentVariation();

   Float64 depth = 0;
   switch( segZone )
   {
   case pgsTypes::sztLeftPrismatic:
      depth = GetValue(IDC_LEFT_PRISMATIC_FLANGE_DEPTH,  pDisplayUnits->GetComponentDimUnit() );
      break;

   case pgsTypes::sztLeftTapered:
      depth = GetValue(IDC_LEFT_TAPERED_FLANGE_DEPTH, pDisplayUnits->GetComponentDimUnit() );
      break;

   case pgsTypes::sztRightTapered:
      depth = GetValue(IDC_RIGHT_TAPERED_FLANGE_DEPTH,  pDisplayUnits->GetComponentDimUnit() );
      break;

   case pgsTypes::sztRightPrismatic:
      depth = GetValue(IDC_RIGHT_PRISMATIC_FLANGE_DEPTH,  pDisplayUnits->GetComponentDimUnit() );
      break;

   default:
      ATLASSERT(false);
      // What is the bottom flange depth if variation is none?
      break;
   }

   return depth;
}

Float64 CGirderSegmentGeneralPage::GetHeight(pgsTypes::SegmentZoneType segZone)
{
   
   auto pBroker = EAFGetBroker();
   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   Float64 height = 0;
   switch( segZone )
   {
   case pgsTypes::sztLeftPrismatic:
      height = GetValue(IDC_LEFT_PRISMATIC_HEIGHT,  pDisplayUnits->GetComponentDimUnit() );
      break;

   case pgsTypes::sztLeftTapered:
      height = GetValue(IDC_LEFT_TAPERED_HEIGHT, pDisplayUnits->GetComponentDimUnit() );
      break;

   case pgsTypes::sztRightTapered:
      height = GetValue(IDC_RIGHT_TAPERED_HEIGHT,  pDisplayUnits->GetComponentDimUnit() );
      break;

   case pgsTypes::sztRightPrismatic:
      height = GetValue(IDC_RIGHT_PRISMATIC_HEIGHT,  pDisplayUnits->GetComponentDimUnit() );
      break;

   default:
      ATLASSERT(false);
      break;
   }

   return height;
}

Float64 CGirderSegmentGeneralPage::GetLength(pgsTypes::SegmentZoneType segZone)
{
   
   auto pBroker = EAFGetBroker();
   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   Float64 length = 0;
   switch( segZone )
   {
   case pgsTypes::sztLeftPrismatic:
      length = GetValue(IDC_LEFT_PRISMATIC_LENGTH,  pDisplayUnits->GetSpanLengthUnit() );
      break;

   case pgsTypes::sztLeftTapered:
      length = GetValue(IDC_LEFT_TAPERED_LENGTH, pDisplayUnits->GetSpanLengthUnit() );
      break;

   case pgsTypes::sztRightTapered:
      length = GetValue(IDC_RIGHT_TAPERED_LENGTH,  pDisplayUnits->GetSpanLengthUnit() );
      break;

   case pgsTypes::sztRightPrismatic:
      length = GetValue(IDC_RIGHT_PRISMATIC_LENGTH,  pDisplayUnits->GetSpanLengthUnit() );
      break;

   default:
      ATLASSERT(false);
      break;
   }

   return length;
}

Float64 CGirderSegmentGeneralPage::GetValue(UINT nIDC,const WBFL::Units::LengthData& lengthUnit)
{
   CWnd* pWnd = GetDlgItem(nIDC);
   const int TEXT_BUFFER_SIZE = 400;
   TCHAR szBuffer[TEXT_BUFFER_SIZE];
   pWnd->GetWindowText(szBuffer,TEXT_BUFFER_SIZE);
   Float64 d;
   if ( _sntscanf_s(szBuffer,_countof(szBuffer),_T("%lf"), &d) != 1 )
   {
      return 0;
   }
   
   d = WBFL::Units::ConvertToSysUnits(d,lengthUnit.UnitOfMeasure );
   return d;
}

Float64 CGirderSegmentGeneralPage::GetSegmentLength()
{
   
   auto pBroker = EAFGetBroker();
   GET_IFACE2(pBroker,IBridge,pBridge);
   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   return pBridge->GetSegmentFramingLength(pParent->m_SegmentKey);
}

pgsTypes::SegmentVariationType CGirderSegmentGeneralPage::GetSegmentVariation()
{
   CComboBox* pCB = (CComboBox*)GetDlgItem(IDC_VARIATION_TYPE);
   int cursel = pCB->GetCurSel();

   pgsTypes::SegmentVariationType variationType;
   variationType = (pgsTypes::SegmentVariationType)pCB->GetItemData(cursel);

   return variationType;
}

void CGirderSegmentGeneralPage::OnSegmentChanged()
{
   // Don't process this event is segment variations parameters are being updated
   // See UpdateSegmentVariationParameters
   if (m_bUpdatingSegmentVariationParameters) return;

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);

   for ( int i = 0; i < 4; i++ )
   {
      pSegment->SetVariationParameters(pgsTypes::SegmentZoneType(i),
                                       GetLength((pgsTypes::SegmentZoneType)i),
                                       GetHeight((pgsTypes::SegmentZoneType)i),
                                       GetBottomFlangeDepth((pgsTypes::SegmentZoneType)i) );
   }

   m_ctrlDrawSegment.Invalidate();
   m_ctrlDrawSegment.UpdateWindow();
}

const CSplicedGirderData* CGirderSegmentGeneralPage::GetGirder() const
{
   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   return &pParent->m_Girder;
}

const CSegmentKey& CGirderSegmentGeneralPage::GetSegmentKey() const
{
   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   return pParent->m_SegmentKey;
}

SegmentIDType CGirderSegmentGeneralPage::GetSegmentID() const
{
   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   return pParent->m_SegmentID;
}

void CGirderSegmentGeneralPage::FillEventList()
{
   CComboBox* pcbConstruct = (CComboBox*)GetDlgItem(IDC_CONSTRUCTION_EVENT);
   CComboBox* pcbErect = (CComboBox*)GetDlgItem(IDC_ERECTION_EVENT);

   int constructIdx = pcbConstruct->GetCurSel();
   int erectIdx = pcbErect->GetCurSel();

   EventIDType constructEventID = (EventIDType)pcbConstruct->GetItemData(constructIdx);
   EventIDType erectionEventID  = (EventIDType)pcbConstruct->GetItemData(erectIdx);

   pcbConstruct->ResetContent();
   pcbErect->ResetContent();

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   EventIndexType nEvents = pParent->m_TimelineMgr.GetEventCount();
   for ( EventIndexType eventIdx = 0; eventIdx < nEvents; eventIdx++ )
   {
      const CTimelineEvent* pTimelineEvent = pParent->m_TimelineMgr.GetEventByIndex(eventIdx);
      EventIDType eventID = pTimelineEvent->GetID();

      CString label;
      label.Format(_T("Event %d: %s"),LABEL_EVENT(eventIdx),pTimelineEvent->GetDescription());

      int idx = pcbConstruct->AddString(label);
      pcbConstruct->SetItemData(idx,eventID);
      if ( eventID == constructEventID )
      {
         pcbConstruct->SetCurSel(idx);
      }

      idx = pcbErect->AddString(label);
      pcbErect->SetItemData(idx,eventID);
      if ( eventID == erectionEventID )
      {
         pcbErect->SetCurSel(idx);
      }
   }

   CString strNewEvent((LPCSTR)IDS_CREATE_NEW_EVENT);
   pcbConstruct->SetItemData(pcbConstruct->AddString(strNewEvent),CREATE_TIMELINE_EVENT);
   pcbErect->SetItemData(pcbErect->AddString(strNewEvent),CREATE_TIMELINE_EVENT);

   if ( pcbConstruct->GetCurSel() == CB_ERR )
   {
      pcbConstruct->SetCurSel(0);
   }

   if ( pcbErect->GetCurSel() == CB_ERR )
   {
      pcbErect->SetCurSel(0);
   }
}

void CGirderSegmentGeneralPage::OnConstructionEventChanging()
{
   CComboBox* pCB = (CComboBox*)GetDlgItem(IDC_CONSTRUCTION_EVENT);
   m_PrevConstructionEventIdx = pCB->GetCurSel();
}

void CGirderSegmentGeneralPage::OnConstructionEventChanged()
{
   CComboBox* pCB = (CComboBox*)GetDlgItem(IDC_CONSTRUCTION_EVENT);
   int curSel = pCB->GetCurSel();
   EventIDType eventID = (EventIDType)pCB->GetItemData(curSel);
   if ( eventID == CREATE_TIMELINE_EVENT )
   {
      eventID = CreateEvent();
      if ( eventID == INVALID_ID )
      {
         pCB->SetCurSel(m_PrevConstructionEventIdx);
         return;
      }
      else
      {
         FillEventList();
      }
   }

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   pParent->m_TimelineMgr.SetSegmentConstructionEventByID(pParent->m_SegmentID,eventID);

   CDataExchange dx(this,FALSE);
   DDX_CBItemData(&dx,IDC_CONSTRUCTION_EVENT,eventID);
}
   
void CGirderSegmentGeneralPage::OnErectionEventChanging()
{
   CComboBox* pCB = (CComboBox*)GetDlgItem(IDC_ERECTION_EVENT);
   m_PrevErectionEventIdx = pCB->GetCurSel();
}

void CGirderSegmentGeneralPage::OnErectionEventChanged()
{
   CComboBox* pCB = (CComboBox*)GetDlgItem(IDC_ERECTION_EVENT);
   int curSel = pCB->GetCurSel();
   EventIDType eventID = (EventIDType)pCB->GetItemData(curSel);
   if ( eventID == CREATE_TIMELINE_EVENT )
   {
      eventID = CreateEvent();
      if ( eventID == INVALID_ID )
      {
         pCB->SetCurSel(m_PrevErectionEventIdx);
         return;
      }
      else
      {
         FillEventList();
      }
   }

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   pParent->m_TimelineMgr.SetSegmentErectionEventByID(pParent->m_SegmentID,eventID);

   CDataExchange dx(this,FALSE);
   DDX_CBItemData(&dx,IDC_ERECTION_EVENT,eventID);
}

EventIDType CGirderSegmentGeneralPage::CreateEvent()
{
   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   CTimelineEventDlg dlg(pParent->m_TimelineMgr,INVALID_INDEX,FALSE);
   if ( dlg.DoModal() == IDOK )
   {
      EventIndexType eventIdx;
      pParent->m_TimelineMgr.AddTimelineEvent(*dlg.m_pTimelineEvent,true,&eventIdx);
      EventIDType eventID = pParent->m_TimelineMgr.GetEventByIndex(eventIdx)->GetID();
      m_bWasEventCreated = true;
      return eventID;
  }

   return INVALID_ID;
}

void CGirderSegmentGeneralPage::OnConcreteStrength()
{
   UpdateConcreteControls();
}

void CGirderSegmentGeneralPage::InitBottomFlangeDepthControls()
{
   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   const GirderLibraryEntry* pLibEntry = pParent->m_Girder.GetGirderLibraryEntry();
   auto factory = pLibEntry->GetBeamFactory();
   auto splicedBeamFactory = std::dynamic_pointer_cast<PGS::Beams::SplicedBeamFactory>(factory);
   ATLASSERT(splicedBeamFactory != nullptr); // spliced girders must support the PGS::Beams::SplicedBeamFactory interface
   if ( !splicedBeamFactory || !splicedBeamFactory->CanBottomFlangeDepthVary() )
   {
      // bottom flange depth is not variable... hide the controls
      GetDlgItem( IDC_BOTTOM_FLANGE_DEPTH               )->ShowWindow(SW_HIDE);
      GetDlgItem( IDC_LEFT_PRISMATIC_FLANGE_DEPTH       )->ShowWindow(SW_HIDE);
      GetDlgItem( IDC_LEFT_PRISMATIC_FLANGE_DEPTH_UNIT  )->ShowWindow(SW_HIDE);
      GetDlgItem( IDC_LEFT_TAPERED_FLANGE_DEPTH         )->ShowWindow(SW_HIDE);
      GetDlgItem( IDC_LEFT_TAPERED_FLANGE_DEPTH_UNIT    )->ShowWindow(SW_HIDE);
      GetDlgItem( IDC_RIGHT_TAPERED_FLANGE_DEPTH        )->ShowWindow(SW_HIDE);
      GetDlgItem( IDC_RIGHT_TAPERED_FLANGE_DEPTH_UNIT   )->ShowWindow(SW_HIDE);
      GetDlgItem( IDC_RIGHT_PRISMATIC_FLANGE_DEPTH      )->ShowWindow(SW_HIDE);
      GetDlgItem( IDC_RIGHT_PRISMATIC_FLANGE_DEPTH_UNIT )->ShowWindow(SW_HIDE);
   }
}

void CGirderSegmentGeneralPage::InitEndBlockControls()
{
   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);

   const GirderLibraryEntry* pLibEntry = pParent->m_Girder.GetGirderLibraryEntry();
   auto factory = pLibEntry->GetBeamFactory();
   auto splicedBeamFactory = std::dynamic_pointer_cast<PGS::Beams::SplicedBeamFactory>(factory);

   bool bSupportsEndBlocks = splicedBeamFactory->SupportsEndBlocks();

   if ( !bSupportsEndBlocks )
   {
      GetDlgItem(IDC_END_BLOCK_LENGTH_LABEL)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_END_BLOCK_TRANSITION_LABEL)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_END_BLOCK_WIDTH_LABEL)->ShowWindow(SW_HIDE);

      GetDlgItem(IDC_LEFT_END_BLOCK_LABEL)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_LEFT_END_BLOCK_LENGTH)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_LEFT_END_BLOCK_LENGTH_UNIT)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_LEFT_END_BLOCK_TRANSITION)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_LEFT_END_BLOCK_TRANSITION_UNIT)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_LEFT_END_BLOCK_WIDTH)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_LEFT_END_BLOCK_WIDTH_UNIT)->ShowWindow(SW_HIDE);

      GetDlgItem(IDC_RIGHT_END_BLOCK_LABEL)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_RIGHT_END_BLOCK_LENGTH)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_RIGHT_END_BLOCK_LENGTH_UNIT)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_RIGHT_END_BLOCK_TRANSITION)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_RIGHT_END_BLOCK_TRANSITION_UNIT)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_RIGHT_END_BLOCK_WIDTH)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_RIGHT_END_BLOCK_WIDTH_UNIT)->ShowWindow(SW_HIDE);
   }
}

void CGirderSegmentGeneralPage::InitWebThickeningControls()
{
   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   const GirderLibraryEntry* pLibEntry = pParent->m_Girder.GetGirderLibraryEntry();
   auto factory = pLibEntry->GetBeamFactory();
   auto splicedBeamFactory = std::dynamic_pointer_cast<PGS::Beams::SplicedBeamFactory>(factory);

   bool bSupportsWebThickening = splicedBeamFactory && splicedBeamFactory->SupportsWebThickening();

   // Controls are only relevant when the factory supports web thickening AND
   // an interior permanent pier lies within this segment. Use IBridge::GetPierLocation
   // (Segment Coordinate System) to avoid unstable station-based arithmetic.
   bool bHasInteriorPier = false;
   Float64 pierXs = -1.0;
   if (bSupportsWebThickening)
   {
      auto pBroker = EAFGetBroker();
      GET_IFACE2(pBroker, IBridge, pBridge);
      const CSegmentKey& segmentKey = pParent->m_SegmentKey;
      Float64 segmentLength = pBridge->GetSegmentLength(segmentKey);
      PierIndexType nPiers = pBridge->GetPierCount();
      for (PierIndexType pierIdx = 0; pierIdx < nPiers && !bHasInteriorPier; pierIdx++)
      {
         if (pBridge->IsInteriorPier(pierIdx))
         {
            const auto Xs = pBridge->GetPierLocationInSegment(pierIdx, segmentKey);
            if (Xs && 0.0 < *Xs && *Xs < segmentLength)
            {
               bHasInteriorPier = true;
               pierXs = *Xs;
            }
         }
      }
   }

   if (!bSupportsWebThickening || !bHasInteriorPier)
   {
      GetDlgItem(IDC_WEB_THICKENING_WIDTH_HEADER)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_WEB_THICKENING_LENGTH_HEADER)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_WEB_THICKENING_TRANSITION_HEADER)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_WEB_THICKENING_LABEL)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_WEB_THICKENING_WIDTH)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_WEB_THICKENING_WIDTH_UNIT)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_WEB_THICKENING_LENGTH)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_WEB_THICKENING_LENGTH_UNIT)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_WEB_THICKENING_TRANSITION)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_WEB_THICKENING_TRANSITION_UNIT)->ShowWindow(SW_HIDE);
      GetDlgItem(IDC_INTERIOR_PIER_LOCATION_LABEL)->ShowWindow(SW_HIDE);
   }
   else
   {
      auto pBroker = EAFGetBroker();
      GET_IFACE2(pBroker, IEAFDisplayUnits, pDisplayUnits);
      const auto& spanLengthUnit = pDisplayUnits->GetSpanLengthUnit();

      CString strPierLocation;
      strPierLocation.Format(_T("Interior Pier CL Location measured from start of segment: %s"), FormatDimension(pierXs, pDisplayUnits->GetSpanLengthUnit(), true));
      CDataExchange dx(this, FALSE);
      DDX_Text(&dx, IDC_INTERIOR_PIER_LOCATION_LABEL, strPierLocation);
   }
}

void CGirderSegmentGeneralPage::OnBnClickedBottomFlangeDepth()
{
   auto bEnable = GetSectionVariationControlState();

   // if the input is enabled because of the section variation type,
   // show the default value, otherwise the input isn't applicable to
   // this input type and the edit control should be blank when disabled.
   for ( int i = 0; i < 4; i++ )
   {
      m_ctrlBottomFlangeDepth[i].ShowDefaultWhenDisabled(bEnable[i]);
   }

   BOOL bChecked = IsDlgButtonChecked(IDC_BOTTOM_FLANGE_DEPTH);
   if ( !bChecked )
   {
      bEnable[0] = FALSE;
      bEnable[1] = FALSE;
      bEnable[2] = FALSE;
      bEnable[3] = FALSE;
   }

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
   CPrecastSegmentData* pSegment = pParent->m_Girder.GetSegment(pParent->m_SegmentKey.segmentIndex);
   BOOL bStartDepthFixed = FALSE;
   if ( pSegment->GetPrevSegment() && pSegment->GetPrevSegment()->GetVariationType() == pgsTypes::svtNone )
   {
      bStartDepthFixed = TRUE;
   }

   BOOL bEndDepthFixed = FALSE;
   if ( pSegment->GetNextSegment() && pSegment->GetNextSegment()->GetVariationType() == pgsTypes::svtNone )
   {
      bEndDepthFixed = TRUE;
   }

   m_ctrlBottomFlangeDepth[pgsTypes::sztLeftPrismatic].EnableWindow(bStartDepthFixed ? FALSE : bEnable[pgsTypes::sztLeftPrismatic]);
   GetDlgItem( IDC_LEFT_PRISMATIC_FLANGE_DEPTH_UNIT  )->EnableWindow(bEndDepthFixed ? FALSE : bEnable[pgsTypes::sztLeftPrismatic]);
   
   m_ctrlBottomFlangeDepth[pgsTypes::sztLeftTapered].EnableWindow(bEnable[pgsTypes::sztLeftTapered]);
   GetDlgItem( IDC_LEFT_TAPERED_FLANGE_DEPTH_UNIT    )->EnableWindow(bEnable[pgsTypes::sztLeftTapered]);
   
   m_ctrlBottomFlangeDepth[pgsTypes::sztRightTapered].EnableWindow(bEnable[pgsTypes::sztRightTapered]);
   GetDlgItem( IDC_RIGHT_TAPERED_FLANGE_DEPTH_UNIT   )->EnableWindow(bEnable[pgsTypes::sztRightTapered]);
   
   m_ctrlBottomFlangeDepth[pgsTypes::sztRightPrismatic].EnableWindow(bEndDepthFixed ? FALSE : bEnable[pgsTypes::sztRightPrismatic]);
   GetDlgItem( IDC_RIGHT_PRISMATIC_FLANGE_DEPTH_UNIT )->EnableWindow(bEndDepthFixed ? FALSE : bEnable[pgsTypes::sztRightPrismatic]);

   pSegment->EnableVariableBottomFlangeDepth(bChecked == TRUE ? true : false);
}

void CGirderSegmentGeneralPage::OnHelp()
{
   EAFHelp(EAFGetDocument()->GetDocumentationSetName(),IDH_SEGMENTDETAILS_GENERAL);
}

BOOL CGirderSegmentGeneralPage::OnSetActive()
{
   BOOL bResult = __super::OnSetActive();

   OnVariationTypeChanged();

   return bResult;
}

void CGirderSegmentGeneralPage::UpdateHaunchAndCamberControls()
{
   
   auto pBroker = EAFGetBroker();
   GET_IFACE2_NOCHECK(pBroker,IEAFDisplayUnits,pDisplayUnits);
   GET_IFACE2(pBroker,IBridgeDescription,pBridgeDescr);
   // We can pull haunch data high level information from here since we know that none of the pages in the dialog will change them
   const CBridgeDescription2* pBridge = pBridgeDescr->GetBridgeDescription();

   pgsTypes::HaunchInputDepthType inputType = pBridge->GetHaunchInputDepthType();
   pgsTypes::HaunchInputLocationType haunchInputLocationType = pBridge->GetHaunchInputLocationType();
   pgsTypes::HaunchLayoutType haunchLayoutType = pBridge->GetHaunchLayoutType();
   pgsTypes::HaunchInputDistributionType haunchInputDistributionType = pBridge->GetHaunchInputDistributionType();

   const CDeckDescription2* pDeck = pBridge->GetDeckDescription();

   if (inputType == pgsTypes::hidACamber)
   {
      ATLASSERT(0); // spliced segments cannot have "A" descr
      EnableHaunchAndCamberControls(FALSE,FALSE,true);
      return;
   }
   else if (pDeck->GetDeckType() == pgsTypes::sdtNone)
   {
      EnableHaunchAndCamberControls(FALSE,FALSE,true);
      return;
   }

   // direct haunch input is all we can deal with
   if (inputType == pgsTypes::hidHaunchDirectly)
   {
      GetDlgItem(IDC_SLAB_OFFSET_GROUP)->SetWindowText(_T("Haunch Depth"));
   }
   else
   {
      GetDlgItem(IDC_SLAB_OFFSET_GROUP)->SetWindowText(_T("Haunch+Slab Depth"));
   }

   Float64 Tdeck;
   if (pDeck->GetDeckType() == pgsTypes::sdtCompositeSIP)
   {
      Tdeck = pDeck->GrossDepth + pDeck->PanelDepth;
   }
   else
   {
      Tdeck = pDeck->GrossDepth;
   }

   CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();

   Float64 haunchDepth;
   CString strHaunchVal;
   if (haunchInputLocationType == pgsTypes::hilSame4Bridge && 
      ((haunchInputDistributionType == pgsTypes::hidUniform) || (haunchLayoutType == pgsTypes::hltAlongSegments && haunchInputDistributionType == pgsTypes::hidAtEnds)))
   {
      // Put whole bridge value into disabled controls if needed
      EnableHaunchAndCamberControls(FALSE,FALSE,true);

      std::vector<Float64> allBridgeHaunches = pBridge->GetDirectHaunchDepths();

      haunchDepth = allBridgeHaunches.front() + (inputType == pgsTypes::hidHaunchPlusSlabDirectly ? Tdeck : 0.0); // add deck depth if needed
      strHaunchVal.Format(_T("%s"),FormatDimension(haunchDepth,pDisplayUnits->GetComponentDimUnit(),false));
      m_ctrlStartHaunch.SetWindowText(strHaunchVal);

      haunchDepth = allBridgeHaunches.back() + (inputType == pgsTypes::hidHaunchPlusSlabDirectly ? Tdeck : 0.0);
      strHaunchVal.Format(_T("%s"),FormatDimension(haunchDepth,pDisplayUnits->GetComponentDimUnit(),false));
      m_ctrlEndHaunch.SetWindowText(strHaunchVal);
   }
   else if (haunchLayoutType == pgsTypes::hltAlongSegments && 
            (haunchInputLocationType == pgsTypes::hilSame4AllGirders || haunchInputLocationType == pgsTypes::hilPerEach) &&
             haunchInputDistributionType == pgsTypes::hidAtEnds)
         {
      // Data is input at both ends. Only enable input if per-segment
      BOOL bEnable = haunchInputLocationType == pgsTypes::hilPerEach ? TRUE : FALSE;
      EnableHaunchAndCamberControls(bEnable,bEnable,true);

      std::vector<Float64> haunches = pParent->m_Girder.GetDirectHaunchDepths(pParent->m_SegmentKey.segmentIndex,true);

      haunchDepth = haunches.front() + (inputType == pgsTypes::hidHaunchPlusSlabDirectly ? Tdeck : 0.0);
      strHaunchVal.Format(_T("%s"),FormatDimension(haunchDepth,pDisplayUnits->GetComponentDimUnit(),false));
      m_ctrlStartHaunch.SetWindowText(strHaunchVal);

      haunchDepth = haunches.back() + (inputType == pgsTypes::hidHaunchPlusSlabDirectly ? Tdeck : 0.0);
      strHaunchVal.Format(_T("%s"),FormatDimension(haunchDepth,pDisplayUnits->GetComponentDimUnit(),false));
      m_ctrlEndHaunch.SetWindowText(strHaunchVal);
   }
   else if (haunchLayoutType == pgsTypes::hltAlongSegments &&
      (haunchInputLocationType == pgsTypes::hilSame4AllGirders || haunchInputLocationType == pgsTypes::hilPerEach) &&
      haunchInputDistributionType == pgsTypes::hidUniform)
   {
      // Data is input uniformly along span. Put in Start location
      BOOL bEnable = haunchInputLocationType == pgsTypes::hilPerEach ? TRUE : FALSE;
      EnableHaunchAndCamberControls(bEnable,bEnable,false);

      std::vector<Float64> haunches = pParent->m_Girder.GetDirectHaunchDepths(pParent->m_SegmentKey.segmentIndex,true);

      haunchDepth = haunches.front() + (inputType == pgsTypes::hidHaunchPlusSlabDirectly ? Tdeck : 0.0);
      strHaunchVal.Format(_T("%s"),FormatDimension(haunchDepth,pDisplayUnits->GetComponentDimUnit(),false));
      m_ctrlStartHaunch.SetWindowText(strHaunchVal);
         }
         else
         {
      EnableHaunchAndCamberControls(FALSE,FALSE,true);
   }
}

void CGirderSegmentGeneralPage::UpdateHaunchAndCamberData(CDataExchange* pDX)
{
   
   auto pBroker = EAFGetBroker();
   GET_IFACE2_NOCHECK(pBroker,IEAFDisplayUnits,pDisplayUnits);
   GET_IFACE2(pBroker,IBridgeDescription,pBridgeDescr);
   // We can pull haunch data high level information from here since we know that none of the pages in the dialog will change them
   const CBridgeDescription2* pBridgeDesc = pBridgeDescr->GetBridgeDescription();

   pgsTypes::HaunchInputDepthType inputType = pBridgeDesc->GetHaunchInputDepthType();
   pgsTypes::HaunchInputLocationType haunchInputLocationType = pBridgeDesc->GetHaunchInputLocationType();
   pgsTypes::HaunchLayoutType haunchLayoutType = pBridgeDesc->GetHaunchLayoutType();
   pgsTypes::HaunchInputDistributionType haunchInputDistributionType = pBridgeDesc->GetHaunchInputDistributionType();

   const CDeckDescription2* pDeck = pBridgeDesc->GetDeckDescription();
   if (pDeck->GetDeckType() == pgsTypes::sdtNone || inputType == pgsTypes::hidACamber)
   {
            return;
         }

   if (haunchLayoutType == pgsTypes::hltAlongSegments && haunchInputLocationType == pgsTypes::hilPerEach &&
      (haunchInputDistributionType == pgsTypes::hidAtEnds || haunchInputDistributionType == pgsTypes::hidUniform))
   {
      Float64 Tdeck;
      if (pDeck->GetDeckType() == pgsTypes::sdtCompositeSIP)
      {
         Tdeck = pDeck->GrossDepth + pDeck->PanelDepth;
      }
      else
      {
         Tdeck = pDeck->GrossDepth;
      }

      Float64 minHaunch = pBridgeDesc->GetMinimumAllowableHaunchDepth(inputType);

      CString strMinValError;
      if (inputType == pgsTypes::hidHaunchPlusSlabDirectly)
      {
         strMinValError.Format(_T("Haunch+Slab Depth must be greater or equal to deck depth+fillet (%s)"),FormatDimension(minHaunch,pDisplayUnits->GetComponentDimUnit()));
      }
      else
      {
         strMinValError.Format(_T("Haunch Depth must be greater or equal to fillet (%s)"),FormatDimension(minHaunch,pDisplayUnits->GetComponentDimUnit()));
      }

      // Get current values out of the controls
      CDataExchange dx(this,TRUE);
      Float64 haunchDepth;
      DDX_UnitValueAndTag(&dx,IDC_START_SLAB_OFFSET,IDC_START_SLAB_OFFSET_UNIT,haunchDepth,pDisplayUnits->GetComponentDimUnit());
      if (::IsLT(haunchDepth,minHaunch))
      {
         pDX->PrepareCtrl(IDC_START_SLAB_OFFSET);
         AfxMessageBox(strMinValError);
         pDX->Fail();
      }

      CGirderSegmentDlg* pParent = (CGirderSegmentDlg*)GetParent();
      haunchDepth -= (inputType == pgsTypes::hidHaunchPlusSlabDirectly ? Tdeck : 0.0);
      std::vector<Float64> haunchDepths(1,haunchDepth); // only value needed if haunchInputDistributionType == pgsTypes::hidUniform

      if (haunchInputDistributionType == pgsTypes::hidAtEnds)
      {
         DDX_UnitValueAndTag(&dx,IDC_END_SLAB_OFFSET,IDC_END_SLAB_OFFSET_UNIT,haunchDepth,pDisplayUnits->GetComponentDimUnit());
         if (::IsLT(haunchDepth,minHaunch))
         {
            pDX->PrepareCtrl(IDC_END_SLAB_OFFSET);
            AfxMessageBox(strMinValError);
            pDX->Fail();
   }

         haunchDepth -= (inputType == pgsTypes::hidHaunchPlusSlabDirectly ? Tdeck : 0.0);
         haunchDepths.push_back(haunchDepth);

         pParent->m_Girder.SetDirectHaunchDepths(pParent->m_SegmentKey.segmentIndex,haunchDepths);
   }
   else
   {
         // uniform
         pParent->m_Girder.SetDirectHaunchDepths(haunchDepths);
      }
   }
}

void CGirderSegmentGeneralPage::EnableHaunchAndCamberControls(BOOL bStartControls,BOOL bEndControls, bool bShowBoth)
{
   GetDlgItem(IDC_START_SLAB_OFFSET_LABEL)->EnableWindow(bStartControls);
   GetDlgItem(IDC_START_SLAB_OFFSET)->EnableWindow(bStartControls);
   GetDlgItem(IDC_START_SLAB_OFFSET_UNIT)->EnableWindow(bStartControls);

   GetDlgItem(IDC_END_SLAB_OFFSET_LABEL)->EnableWindow(bEndControls);
   GetDlgItem(IDC_END_SLAB_OFFSET)->EnableWindow(bEndControls);
   GetDlgItem(IDC_END_SLAB_OFFSET_UNIT)->EnableWindow(bEndControls);

   int showEnd = bShowBoth ? SW_SHOW : SW_HIDE;
   GetDlgItem(IDC_END_SLAB_OFFSET_LABEL)->ShowWindow(showEnd);
   GetDlgItem(IDC_END_SLAB_OFFSET)->ShowWindow(showEnd);
   GetDlgItem(IDC_END_SLAB_OFFSET_UNIT)->ShowWindow(showEnd);
}
