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

// AlignmentPlanView.cpp : implementation file
//

#include "stdafx.h"
#include "resource.h"
#include "PGSuperApp.h"
#include "AlignmentProfileView.h"
#include "ProfileDisplayObjectEvents.h"
#include "PGSuperDocBase.h"
#include <IFace\DrawBridgeSettings.h>
#include "PGSuperColors.h"
#include "BridgeDisplayObjectEvents.h"

#include <IFace/Tools.h>
#include <IFace\Alignment.h>
#include <IFace\Bridge.h>
#include <EAF\EAFDisplayUnits.h>
#include <IFace/PointOfInterest.h>


#include <algorithm>
#include <System\Flags.h>


#define TITLE_DISPLAY_LIST       0
#define PROFILE_DISPLAY_LIST     1
#define BRIDGE_DISPLAY_LIST      2
#define LABEL_DISPLAY_LIST       3

#define PROFILE_ID   -300
#define BRIDGE_ID    -400

/////////////////////////////////////////////////////////////////////////////
// CAlignmentProfileView

IMPLEMENT_DYNCREATE(CAlignmentProfileView, CBridgeViewPane)

CAlignmentProfileView::CAlignmentProfileView()
{
}

CAlignmentProfileView::~CAlignmentProfileView()
{
}


BEGIN_MESSAGE_MAP(CAlignmentProfileView, CBridgeViewPane)
	//{{AFX_MSG_MAP(CAlignmentProfileView)
	ON_COMMAND(ID_VIEWSETTINGS, OnViewSettings)
	//}}AFX_MSG_MAP
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CAlignmentProfileView drawing

void CAlignmentProfileView::OnInitialUpdate() 
{
   EnableToolTips();
   CBridgeViewPane::OnInitialUpdate();
}

void CAlignmentProfileView::BuildDisplayLists()
{
   m_pDispMgr->EnableLBtnSelect(TRUE);
   m_pDispMgr->EnableRBtnSelect(TRUE);
   m_pDispMgr->SetSelectionLineColor(SELECTED_OBJECT_LINE_COLOR);
   m_pDispMgr->SetSelectionFillColor(SELECTED_OBJECT_FILL_COLOR);

   CPGSDocBase* pDoc = (CPGSDocBase*)GetDocument();
   UINT settings = pDoc->GetAlignmentEditorSettings();
   auto mode = WBFL::System::IsAnySet(settings, IDP_AP_DRAW_ISOTROPIC) ? WBFL::DManip::MapMode::Isotropic : WBFL::DManip::MapMode::Anisotropic;
   CBridgeViewPane::SetMappingMode(mode);

   // Setup display lists
   m_pDispMgr->CreateDisplayList(LABEL_DISPLAY_LIST);
   m_pDispMgr->CreateDisplayList(TITLE_DISPLAY_LIST);
   m_pDispMgr->CreateDisplayList(BRIDGE_DISPLAY_LIST);
   m_pDispMgr->CreateDisplayList(PROFILE_DISPLAY_LIST);
}

/////////////////////////////////////////////////////////////////////////////
// CAlignmentProfileView diagnostics

#ifdef _DEBUG
void CAlignmentProfileView::AssertValid() const
{
   AFX_MANAGE_STATE(AfxGetAppModuleState());
	CBridgeViewPane::AssertValid();
}

void CAlignmentProfileView::Dump(CDumpContext& dc) const
{
	CBridgeViewPane::Dump(dc);
}
#endif //_DEBUG

/////////////////////////////////////////////////////////////////////////////
// CBridgePlanView message handlers

void CAlignmentProfileView::OnUpdate(CView* pSender, LPARAM lHint, CObject* pHint) 
{
   if (UpdateError(lHint, pHint)) return; // OnDraw shows the message

   CBridgeViewPane::OnUpdate(pSender,lHint,pHint);
   UpdateDisplayObjects();
   UpdateDrawingScale();
   Invalidate();
   UpdateWindow();
}

void CAlignmentProfileView::HandleLButtonDblClk(UINT nFlags, CPoint logPoint) 
{
   GetFrame()->SendMessage(WM_COMMAND,ID_PROJECT_PROFILE,0);
}

void CAlignmentProfileView::HandleContextMenu(CWnd* pWnd,CPoint logPoint)
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   CPGSDocBase* pDoc = (CPGSDocBase*)GetDocument();
   auto pMenu = WBFL::EAF::Menu::CreateContextMenu(pDoc->GetPluginCommandManager());
   pMenu->LoadMenu(IDR_ALIGNMENT_PROFILE_CTX,nullptr);

   if ( logPoint.x < 0 || logPoint.y < 0 )
   {
      // the context menu key or Shift+F10 was pressed
      // need some real coordinates (how about the center of the client area)
      CRect rClient;
      GetClientRect(&rClient);
      CPoint center = rClient.TopLeft();
      ClientToScreen(&center);
      logPoint = center;
   }

   const std::map<IDType,IAlignmentProfileViewEventCallback*>& callbacks = pDoc->GetAlignmentProfileViewCallbacks();
   std::map<IDType,IAlignmentProfileViewEventCallback*>::const_iterator callbackIter(callbacks.begin());
   std::map<IDType,IAlignmentProfileViewEventCallback*>::const_iterator callbackIterEnd(callbacks.end());
   for ( ; callbackIter != callbackIterEnd; callbackIter++ )
   {
      IAlignmentProfileViewEventCallback* pCallback = callbackIter->second;
      pCallback->OnBackgroundContextMenu(pMenu);
   }


   pMenu->TrackPopupMenu(TPM_LEFTALIGN | TPM_RIGHTBUTTON, logPoint.x, logPoint.y, this);
}

void CAlignmentProfileView::OnViewSettings() 
{
   ((CPGSDocBase*)GetDocument())->EditBridgeViewSettings(VS_BRIDGE_PROFILE);
}

void CAlignmentProfileView::UpdateDisplayObjects()
{
   CWaitCursor wait;

   CDManipClientDC dc(this);

   m_pDispMgr->ClearDisplayObjects();

   BuildTitleDisplayObjects();
   BuildProfileDisplayObjects();
   BuildBridgeDisplayObjects();
   BuildLabelDisplayObjects();

   CPGSDocBase* pDoc = (CPGSDocBase*)GetDocument();
   UINT settings = pDoc->GetAlignmentEditorSettings();
   auto mode = WBFL::System::IsAnySet(settings, IDP_AP_DRAW_ISOTROPIC) ? WBFL::DManip::MapMode::Isotropic : WBFL::DManip::MapMode::Anisotropic;
   CBridgeViewPane::SetMappingMode(mode);
}

void CAlignmentProfileView::BuildTitleDisplayObjects()
{
   auto title_list = m_pDispMgr->FindDisplayList(TITLE_DISPLAY_LIST);

   title_list->Clear();

   auto title = WBFL::DManip::ViewTitle::Create();

   title->SetText(_T("Profile"));
   title_list->AddDisplayObject(title);
}

void CAlignmentProfileView::BuildProfileDisplayObjects()
{
   auto display_list = m_pDispMgr->FindDisplayList(PROFILE_DISPLAY_LIST);
   display_list->Clear();

   
   auto pBroker = EAFGetBroker();

   GET_IFACE2(pBroker,IRoadway,pRoadway);

   Float64 n = 10;
   Float64 start_station, start_elevation, start_grade;
   Float64 end_station, end_elevation, end_grade;
   WBFL::Geometry::Point2d pntStart, pntEnd;
   pntStart = pRoadway->GetStartPoint(n,&start_station,&start_elevation,&start_grade);
   pntEnd = pRoadway->GetEndPoint(n,&end_station,  &end_elevation,  &end_grade);

   // The profile is represented on the screen by a poly line object
   auto doProfile = WBFL::DManip::PolyLineDisplayObject::Create();
   doProfile->SetWidth(PROFILE_LINE_WEIGHT);
   doProfile->SetColor(PROFILE_COLOR);
   doProfile->SetPointType(WBFL::DManip::PointType::None);
   doProfile->SetSelectionType(WBFL::DManip::SelectionType::All);
   doProfile->SetID(PROFILE_ID);

   auto doLeftCurb = WBFL::DManip::PolyLineDisplayObject::Create();
   doLeftCurb->SetWidth(1);
   doLeftCurb->SetColor(RED);
   doLeftCurb->SetPointType(WBFL::DManip::PointType::None);

   auto doRightCurb = WBFL::DManip::PolyLineDisplayObject::Create();
   doRightCurb->SetWidth(1);
   doRightCurb->SetColor(GREEN);
   doRightCurb->SetPointType(WBFL::DManip::PointType::None);

   // Register an event sink with the alignment object so that we can handle double clicks
   // on the alignment differently then a general dbl-click
   auto events = std::make_shared<CProfileDisplayObjectEvents>(pBroker, m_pFrame, doProfile);
   doProfile->RegisterEventSink(events);
   doProfile->SetToolTipText(_T("Double click to edit profile.\r\nRight click for more options."));
   doProfile->SetMaxTipWidth(TOOLTIP_WIDTH);
   doProfile->SetTipDisplayTime(TOOLTIP_DURATION);

   GET_IFACE2(pBroker,IBridge,pBridge);
   Float64 leftOffset  = pBridge->GetLeftCurbOffset((PierIndexType)0);
   Float64 rightOffset = pBridge->GetRightCurbOffset((PierIndexType)0);

   // model the profile as a series of individual points

   // get we want the stations at all roadway sections
   GET_IFACE2(pBroker, IRoadwayData, pRoadwayData);
   const auto roadwaySectionData = pRoadwayData->GetRoadwaySectionData();
   auto nSectionTemplates = roadwaySectionData.RoadwaySectionTemplates.size();
   
   // we also want to use a minimum of nPoints
   long nPoints = 50;

   // create a vector of stations
   std::vector<Float64> vStations;
   vStations.resize(nPoints);
   Float64 station_inc = (end_station - start_station)/(nPoints-1);
   Float64 station = start_station - station_inc;
   std::generate(std::begin(vStations), std::end(vStations), [&]() {return station += station_inc;}); // generate nPoint stations
   if (1 < roadwaySectionData.RoadwaySectionTemplates.size())
   {
      for (const auto& sectionTemplate : roadwaySectionData.RoadwaySectionTemplates) // add section template locations, if there is more than one
      {
         vStations.push_back(sectionTemplate.Station);
      }
   }
   std::sort(std::begin(vStations), std::end(vStations)); // sort and remove duplicates
   vStations.erase(std::unique(std::begin(vStations), std::end(vStations), [](auto& a, auto& b) {return IsEqual(a, b);}), std::end(vStations));

   for(Float64 station : vStations)
   {
      IndexType pglIdx = pRoadway->GetProfileGradeLineIndex(station);
      Float64 offset = pRoadway->GetAlignmentOffset(pglIdx, station);

      Float64 y = pRoadway->GetElevation(station,offset);
      WBFL::Geometry::Point2d pnt;
      pnt.Move(station,y);
      doProfile->AddPoint(pnt);

      if (IsEqual(station, vStations.front()))
      {
         Float64 grade = pRoadway->GetProfileGrade(station);
         auto doText = WBFL::DManip::TextBlock::Create();
         doText->SetPosition(pnt);
         doText->SetText(_T("PGL"));
         doText->SetTextAlign(TA_BOTTOM | TA_LEFT);
         doText->SetBkMode(TRANSPARENT);
         long angle = long(1800.*grade / M_PI);
         angle = (900 < angle && angle < 2700) ? angle - 1800 : angle;
         doText->SetAngle(angle);
         display_list->AddDisplayObject(doText);
      }

      y = pRoadway->GetElevation(station,leftOffset);
      pnt.Move(station,y);
      doLeftCurb->AddPoint(pnt);

      y = pRoadway->GetElevation(station,rightOffset);
      pnt.Move(station,y);
      doRightCurb->AddPoint(pnt);
   }

   display_list->AddDisplayObject(doProfile);
   display_list->AddDisplayObject(doLeftCurb);
   display_list->AddDisplayObject(doRightCurb);
}

void CAlignmentProfileView::BuildBridgeDisplayObjects()
{
   CPGSDocBase* pDoc = (CPGSDocBase*)GetDocument();
   UINT settings = pDoc->GetAlignmentEditorSettings();
   if ( WBFL::System::IsNoneSet(settings, IDP_AP_DRAW_BRIDGE) )
   {
      return;
   }

   auto display_list = m_pDispMgr->FindDisplayList(BRIDGE_DISPLAY_LIST);
   display_list->Clear();

   
   auto pBroker = EAFGetBroker();

   GET_IFACE2(pBroker,IRoadway,pAlignment);
   GET_IFACE2(pBroker,IBridge,pBridge);
   GET_IFACE2(pBroker,IGirder,pIGirder);
   GET_IFACE2(pBroker, IPointOfInterest, pPoi);

   auto doBridge = WBFL::DManip::CompositeDisplayObject::Create();
   doBridge->SetSelectionType(WBFL::DManip::SelectionType::All);
   doBridge->SetID(BRIDGE_ID);
   display_list->AddDisplayObject(doBridge);

   auto events = std::make_shared<CBridgeDisplayObjectEvents>(pBroker,m_pFrame,doBridge,CBridgeDisplayObjectEvents::Profile);
   doBridge->RegisterEventSink(events);
   doBridge->SetToolTipText(_T("Double click to edit bridge.\r\nRight click for more options."));
   doBridge->SetMaxTipWidth(TOOLTIP_WIDTH);
   doBridge->SetTipDisplayTime(TOOLTIP_DURATION);

   GroupIndexType nGroups = pBridge->GetGirderGroupCount();
   GirderIndexType nGirderLines = pBridge->GetGirderlineCount();
   for ( GroupIndexType grpIdx = 0; grpIdx < nGroups; grpIdx++ )
   {
      GirderIndexType nGirders = pBridge->GetGirderCount(grpIdx);
      nGirders = Min(nGirders,nGirderLines);
      CGirderKey girderKey(grpIdx,nGirders-1);
      SegmentIndexType nSegments = pBridge->GetSegmentCount(girderKey);
      for ( SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++ )
      {
         CSegmentKey segmentKey(girderKey,segIdx);

         auto segmentShape = pIGirder->GetSegmentProfile(segmentKey, false/*dont include closures*/);

         PoiList vPoi;
         pPoi->GetPointsOfInterest(segmentKey, POI_START_FACE, &vPoi); // don't use 0L at release... the support points may not be at the ends of the segment
         ATLASSERT(vPoi.size() == 1);
         const pgsPointOfInterest& startPoi = vPoi.front();

         Float64 elev = pIGirder->GetTopGirderChordElevation(startPoi);

         auto [pntPier1, pntEnd1, pntBrg1, pntBrg2, pntEnd2, pntPier2] = pIGirder->GetSegmentEndPoints(segmentKey,pgsTypes::pcGlobal);

         Float64 slope = pBridge->GetSegmentSlope(segmentKey);
         Float64 angle = atan(slope);

         Float64 station,offset;
         pAlignment->GetStationAndOffset(pgsTypes::pcGlobal, pntEnd1, &station, &offset);

#if defined _DEBUG
         Float64 _station, _offset;
         pBridge->GetStationAndOffset(startPoi, &_station, &_offset);
         ATLASSERT(IsEqual(station, _station) && IsEqual(offset, _offset));
#endif

         auto pntTopLeft = segmentShape->GetLocatorPoint(WBFL::Geometry::Shape::LocatorPoint::TopLeft);
         segmentShape->Rotate(pntTopLeft,angle);

         auto [x,y] = pntTopLeft.GetLocation();

         segmentShape->Offset(station-x,elev-y);


         auto doSegment = WBFL::DManip::PointDisplayObject::Create();

         auto strategy = WBFL::DManip::ShapeDrawStrategy::Create();
         strategy->SetShape(segmentShape);
         strategy->SetSolidLineColor(SEGMENT_BORDER_COLOR);
         strategy->SetSolidFillColor(SEGMENT_FILL_COLOR);
         strategy->Fill(true);
         doSegment->SetDrawingStrategy(strategy);

         doBridge->AddDisplayObject(doSegment);
      }
   }
}

void CAlignmentProfileView::BuildLabelDisplayObjects()
{
   auto label_display_list = m_pDispMgr->FindDisplayList(LABEL_DISPLAY_LIST);
   label_display_list->Clear();

   
   auto pBroker = EAFGetBroker();

   // Label Start/End of Bridge
   CPGSDocBase* pDoc = (CPGSDocBase*)GetDocument();
   UINT settings = pDoc->GetAlignmentEditorSettings();
   if ( WBFL::System::IsAnySet(settings, IDP_AP_DRAW_BRIDGE) )
   {
      GET_IFACE2(pBroker,IBridge,pBridge);
      Float64 start_station = pBridge->GetPierStation(0);
      Float64 end_station = pBridge->GetPierStation(pBridge->GetPierCount()-1);
      CreateStationLabel(label_display_list,start_station,_T("Start"),TA_BASELINE | TA_LEFT);
      CreateStationLabel(label_display_list,end_station,  _T("End"),  TA_BASELINE | TA_LEFT);
   }

   // Start/End of station range labels
   GET_IFACE2(pBroker,IRoadway,pRoadway);
   Float64 n = 10;
   Float64 start_station, start_elevation, start_grade;
   Float64 end_station, end_elevation, end_grade;
   WBFL::Geometry::Point2d pntStart, pntEnd;
   pntStart = pRoadway->GetStartPoint(n, &start_station, &start_elevation, &start_grade);
   pntEnd = pRoadway->GetEndPoint(n, &end_station, &end_elevation, &end_grade);
   CreateStationLabel(label_display_list, start_station);
   CreateStationLabel(label_display_list, end_station);

   // Even station labels
   Float64 start, end, station_step;
   GetUniformStationingData(pBroker, start_station, end_station, &start, &end, &station_step);
   Float64 station = start;
   do
   {
      CreateStationLabel(label_display_list, station);
      station += station_step;
   } while (station < end);

   // Label Vertical Curves
   IndexType nVC = pRoadway->GetVertCurveCount();
   for ( IndexType vcIdx = 0; vcIdx < nVC; vcIdx++ )
   {
      auto vc = pRoadway->GetVertCurve(vcIdx);

      auto create_label = [this,&label_display_list](const WBFL::COGO::ProfilePoint& point, LPCTSTR strLabel)
      {
         CreateStationLabel(label_display_list, point.GetStation().GetValue(), point.GetElevation(), strLabel);
      };

      if ( IsZero(vc->GetLength()) )
      {
         create_label(vc->GetPVI(), _T("PVI"));
      }
      else
      {
         const auto bvc = vc->GetBVC();
         const auto evc = vc->GetEVC();
         create_label(bvc, _T("BVC"));
         create_label(evc, _T("EVC"));

         // The low and high points are only labeled if they aren't at an end of the curve
         auto is_inside_curve = [bvc_station = bvc.GetStation().GetValue(), evc_station = evc.GetStation().GetValue()](const WBFL::COGO::ProfilePoint& point)
         {
            const Float64 station = point.GetStation().GetValue();
            return !IsEqual(bvc_station, station) && !IsEqual(station, evc_station);
         };

         const auto low_point = vc->GetLowPoint();
         if (is_inside_curve(low_point))
         {
            create_label(low_point, _T("LP"));
         }

         const auto high_point = vc->GetHighPoint();
         if (is_inside_curve(high_point))
         {
            create_label(high_point, _T("HP"));
         }
      }
   }
}

void CAlignmentProfileView::UpdateDrawingScale()
{
   auto title_display_list = m_pDispMgr->FindDisplayList(TITLE_DISPLAY_LIST);

   if ( title_display_list == nullptr )
   {
      return;
   }

   CDManipClientDC dc(this);

   // before scaling the drawing to fit, hide the title display objects
   // if they aren't hidden, they factor into the bounding box and they
   // mess up the scaling of the drawing.
   //
   // this is the best solution I've been able to come up with.
   title_display_list->HideDisplayObjects(true);

   ScaleToFit();

   title_display_list->HideDisplayObjects(false);
}

void CAlignmentProfileView::CreateStationLabel(std::shared_ptr<WBFL::DManip::iDisplayList> pDisplayList,Float64 station,LPCTSTR strBaseLabel,UINT textAlign)
{
   
   auto pBroker = EAFGetBroker();

   GET_IFACE2(pBroker,IRoadway,pRoadway);

   IndexType pglIdx = pRoadway->GetProfileGradeLineIndex(station);
   Float64 offset = pRoadway->GetAlignmentOffset(pglIdx, station);

   Float64 y = pRoadway->GetElevation(station,offset);
   CreateStationLabel(pDisplayList,station,y,strBaseLabel,textAlign);
}

void CAlignmentProfileView::CreateStationLabel(std::shared_ptr<WBFL::DManip::iDisplayList> pDisplayList,Float64 station,Float64 elevation,LPCTSTR strBaseLabel,UINT textAlign)
{
   
   auto pBroker = EAFGetBroker();

   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   WBFL::Geometry::Point2d p(station,elevation);

   auto doLabel = WBFL::DManip::TextBlock::Create();
   doLabel->SetPosition(p);
   
   CString strLabel;
   if ( strBaseLabel == nullptr )
   {
      strLabel.Format(_T("%s\nEl. %s"),
      ::FormatStation(pDisplayUnits->GetStationFormat(),station),
      ::FormatDimension(elevation,pDisplayUnits->GetAlignmentLengthUnit()));
   }
   else
   {
      strLabel.Format(_T("%s %s\nEl. %s"),
       strBaseLabel,
      ::FormatStation(pDisplayUnits->GetStationFormat(),station),
      ::FormatDimension(elevation,pDisplayUnits->GetAlignmentLengthUnit()));
   }
   doLabel->SetText(strLabel);

   doLabel->SetAngle(900);
   doLabel->SetTextAlign(textAlign);
   doLabel->SetBkMode(TRANSPARENT);
   doLabel->SetPointSize(100);

   pDisplayList->AddDisplayObject(doLabel);
}
