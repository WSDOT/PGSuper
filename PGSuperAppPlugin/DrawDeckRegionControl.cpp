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

// DrawTendonsControl.cpp : implementation file
//

#include "stdafx.h"
#include "PGSuperPluginApp.h"
#include "PGSuperColors.h"
#include "DrawDeckRegionControl.h"
#include "DrawPoints.h"
#include "CastDeckDlg.h"

#include <IFace/Tools.h>
#include <IFace\Bridge.h>

#include <PsgLib\BridgeDescription2.h>



// CDrawDeckRegionControl

IMPLEMENT_DYNAMIC(CDrawDeckRegionControl, CWnd)

CDrawDeckRegionControl::CDrawDeckRegionControl()
{
}

CDrawDeckRegionControl::~CDrawDeckRegionControl()
{
}


BEGIN_MESSAGE_MAP(CDrawDeckRegionControl, CWnd)
   ON_WM_PAINT()
   ON_WM_ERASEBKGND()
END_MESSAGE_MAP()



// CDrawDeckRegionControl message handlers

void CDrawDeckRegionControl::OnPaint()
{
   CPaintDC dc(this); // device context for painting
   // TODO: Add your message handler code here
   // Do not call CWnd::OnPaint() for painting messages

   // setup a clipping region so we don't draw outside of the control boundaries
   CRect rClient;
   GetClientRect(&rClient);
   CRgn rgn;
   rgn.CreateRectRgnIndirect(&rClient);
   dc.SelectClipRgn(&rgn);


   CCastDeckDlg* pParent = (CCastDeckDlg*)GetParent();
   CCastDeckActivity castDeckActivity = pParent->GetCastDeckActivity();
   IndexType nRegions = castDeckActivity.GetCastingRegionCount();

   const auto* pBridgeDesc = pParent->m_TimelineMgr.GetBridgeDescription();

   SpanIndexType nSpans = pBridgeDesc->GetSpanCount();
   PierIndexType nPiers = pBridgeDesc->GetPierCount();

   auto pBroker = EAFGetBroker();
   GET_IFACE2(pBroker, IBridge, pBridge);

   const auto rotation_center = pBridge->GetPierPoints(0, pgsTypes::pcLocal).Alignment;
   const auto end_point = pBridge->GetPierPoints(nPiers-1, pgsTypes::pcLocal).Alignment;

   const auto [x1,y1] = rotation_center.GetLocation();
   const auto [x2,y2] = end_point.GetLocation();

   Float64 dx = x2 - x1;
   Float64 dy = y2 - y1;

   Float64 angle = atan2(dy, dx);

   // Setup the coordinate mapping using the perimeter of the entire deck
   CCastingRegion::RegionType regionType;
   IndexType sequenceIdx;
   auto create_shape = [&rotation_center, angle](const std::vector<WBFL::Geometry::Point2d>& points)
   {
      auto polyShape = std::make_shared<WBFL::Geometry::Polygon>();
      polyShape->AddPoints(points);
      polyShape->Rotate(rotation_center, -angle); // draw the deck horizontal
      return polyShape;
   };

   WBFL::Geometry::CompositeShape compShape;
   compShape.AddShape(create_shape(pBridge->GetDeckCastingRegionPerimeter(0, 4, pgsTypes::pcLocal, &regionType, &sequenceIdx, &castDeckActivity)));
   compShape.AddShape(create_shape(pBridge->GetDeckCastingRegionPerimeter(nRegions - 1, 4, pgsTypes::pcLocal, &regionType, &sequenceIdx, &castDeckActivity)));

   auto rect = compShape.GetBoundingBox();

   Float64 left, top, bottom, right;
   left = rect.Left();
   top = rect.Top();
   bottom = rect.Bottom();
   right = rect.Right();
   WBFL::Graphing::Rect box(left, bottom, right, top);
   WBFL::Graphing::Size size = box.Size();
   WBFL::Graphing::Point org = box.Center();

   rClient.DeflateRect(1, 1, 1, 1);
   CSize sClient = rClient.Size();

   WBFL::Graphing::PointMapper mapper;
   mapper.SetMappingMode(WBFL::Graphing::PointMapper::MapMode::Isotropic);
   mapper.SetWorldExt(size);
   mapper.SetWorldOrg(org);
   mapper.SetDeviceExt(sClient.cx, sClient.cy);
   mapper.SetDeviceOrg(sClient.cx / 2, sClient.cy / 2);

   CPen pen(PS_SOLID, 1, DECK_BORDER_COLOR);
   CBrush pm_brush(DECK_FILL_POS_MOMENT_REGION_COLOR);
   CBrush nm_brush(DECK_FILL_NEG_MOMENT_REGION_COLOR);
   CFont* pFont = GetParent()->GetFont();

   dc.SetBkMode(TRANSPARENT);
   dc.SetTextAlign(TA_BOTTOM | TA_CENTER);

   CPen* pOldPen = dc.SelectObject(&pen);
   CBrush* pOldBrush = dc.SelectObject(&pm_brush);
   CFont* pOldFont = dc.SelectObject(pFont);

   IndexType nPoints = 4; // 10;
   for (IndexType regionIdx = 0; regionIdx < nRegions; regionIdx++)
   {
      CCastingRegion::RegionType regionType;
      IndexType sequenceIdx;
      auto regionPoints = pBridge->GetDeckCastingRegionPerimeter(regionIdx, nPoints, pgsTypes::pcLocal, &regionType, &sequenceIdx, &castDeckActivity);

      dc.SelectObject(regionType == CCastingRegion::Span ? &pm_brush : &nm_brush);

      const auto shape = create_shape(regionPoints);
      PGS::Drawing::DrawPolygon(&dc, mapper, shape->GetPolyPoints());

      // need to label sequence number
      auto shapeProps = shape->GetProperties();
      auto pntCG = shapeProps.GetCentroid();
      WBFL::Graphing::Point cg(pntCG.X(), pntCG.Y());
      LONG dx, dy;
      mapper.WPtoDP(cg, &dx, &dy);
      CString strType(regionType == CCastingRegion::Pier ? _T("-M") : _T("+M"));
      CString strSequence;
      if (regionIdx == 0)
      {
         strSequence.Format(_T("Region:   %d\nSequence: %d\n%s"), LABEL_INDEX(regionIdx), LABEL_INDEX(sequenceIdx),strType);
      }
      else
      {
         strSequence.Format(_T("%d\n%d\n%s"), LABEL_INDEX(regionIdx), LABEL_INDEX(sequenceIdx), strType);
      }
      MultiLineTextOut(&dc, dx, dy, strSequence);
   }

   // Clean up
   dc.SelectObject(pOldPen);
   dc.SelectObject(pOldBrush);
   dc.SelectObject(pOldFont);
}

BOOL CDrawDeckRegionControl::OnEraseBkgnd(CDC* pDC)
{
   // TODO: Add your message handler code here and/or call default
   CRect rClient;
   GetClientRect(&rClient);

   auto* bkBrush = CBrush::FromHandle(::GetSysColorBrush(COLOR_3DFACE));
   auto* pOldBrush = pDC->SelectObject(bkBrush);
   auto* pOldPen = pDC->SelectStockObject(NULL_PEN);
   pDC->Rectangle(&rClient);
   pDC->SelectObject(pOldBrush);
   pDC->SelectObject(pOldPen);
   return CWnd::OnEraseBkgnd(pDC);
}
