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

#include "stdafx.h"
#include "DeckBoundaryBuilder.h"
#include "BridgeHelpers.h"
#include "DeckEdgeBuilder.h"
#include <PsgLib/BridgeDescription2.h>

namespace
{
   constexpr IDType LeftEdgeID = -500;
   constexpr IDType RightEdgeID = -501;
}

CDeckBoundaryBuilder::CDeckBoundaryBuilder(const CBridgeDescription2& bridgeDesc, const WBFL::GenericBridge::Bridge& bridge) : m_BridgeDesc(bridgeDesc), m_Bridge(bridge)
{
}

void CDeckBoundaryBuilder::AddBoundary(IBridgeGeometry* pGeometry, ICogoEngine* pCogoEngine) const
{
   const auto& deck = *m_BridgeDesc.GetDeckDescription();
   if (!IsAdjustableWidthDeck(deck.GetDeckType()))
   {
      CComPtr<IPath> left, right;
      left.CoCreateInstance(CLSID_Path);
      right.CoCreateInstance(CLSID_Path);
      CComQIPtr<ILocate2> locate(pCogoEngine);
      for (GroupIndexType grpIdx = 0; grpIdx < m_BridgeDesc.GetGirderGroupCount(); grpIdx++)
      {
         const auto& group = *m_BridgeDesc.GetGirderGroup(grpIdx);
         for (SegmentIndexType segIdx = 0; segIdx < group.GetGirder(0)->GetSegmentCount(); segIdx++)
         {
            AddGirderEdge(pGeometry, locate, CSegmentKey(grpIdx, 0, segIdx), true, left);
            AddGirderEdge(pGeometry, locate, CSegmentKey(grpIdx, group.GetGirderCount() - 1, segIdx), false, right);
         }
      }
      AddEdges(pGeometry, left, right);
   }
   else if (deck.DeckEdgePoints.size() == 1)
   {
      AddParallelEdges(pGeometry);
   }
   else
   {
      CComPtr<IAlignment> alignment;
      pGeometry->get_BridgeAlignment(&alignment);
      CComPtr<IPath> left, right;
      CDeckEdgeBuilder().BuildDeckEdges(&m_BridgeDesc, pCogoEngine, alignment, &left, &right);
      AddEdges(pGeometry, left, right);
   }

   CComPtr<ISimpleDeckBoundaryFactory> factory;
   factory.CoCreateInstance(CLSID_SimpleDeckBoundaryFactory);
   factory->put_TransverseEdgeID(etStart, ::GetPierLineID(0));
   factory->put_TransverseEdgeType(etStart, setPier);
   factory->put_TransverseEdgeID(etEnd, ::GetPierLineID(m_BridgeDesc.GetPierCount() - 1));
   factory->put_TransverseEdgeType(etEnd, setPier);
   factory->put_EdgeID(stLeft, LeftEdgeID);
   factory->put_EdgeID(stRight, RightEdgeID);
   pGeometry->AddDeckBoundaryFactory(factory);
}

// The edges are parallel to the alignment
void CDeckBoundaryBuilder::AddParallelEdges(IBridgeGeometry* pGeometry) const
{
   const auto& point = m_BridgeDesc.GetDeckDescription()->DeckEdgePoints.front();
   const Float64 origin = point.MeasurementType == pgsTypes::omtAlignment ? 0.0 : m_BridgeDesc.GetAlignmentOffset(); // or measured from the bridge line
   IDType alignmentID;
   pGeometry->get_BridgeAlignmentID(&alignmentID);
   for (const auto& [id, offset] : { std::make_pair(LeftEdgeID, origin - point.LeftEdge), std::make_pair(RightEdgeID, origin + point.RightEdge) })
   {
      CComPtr<IAlignmentOffsetLayoutLineFactory> factory;
      factory.CoCreateInstance(CLSID_AlignmentOffsetLayoutLineFactory);
      factory->put_AlignmentID(alignmentID);
      factory->put_LayoutLineID(id);
      factory->put_Offset(offset);
      pGeometry->AddLayoutLineFactory(factory);
   }
}

void CDeckBoundaryBuilder::AddEdges(IBridgeGeometry* pGeometry, IPath* pLeft, IPath* pRight) const
{
   CComPtr<ISimpleLayoutLineFactory> factory;
   factory.CoCreateInstance(CLSID_SimpleLayoutLineFactory);
   factory->AddPath(LeftEdgeID, pLeft);
   factory->AddPath(RightEdgeID, pRight);
   pGeometry->AddLayoutLineFactory(factory);
}

// The edge is straight between the ends of a segment
void CDeckBoundaryBuilder::AddGirderEdge(IBridgeGeometry* pGeometry, ILocate2* pLocate, const CSegmentKey& segmentKey, bool isLeft, IPath* pPath) const
{
   using Bias = WBFL::GenericBridge::SectionBias;
   const auto& segment = m_Bridge.GetMember(::GetSuperstructureMemberID(segmentKey)).GetSegment(segmentKey.segmentIndex);
   CComPtr<IGirderLine> girderLine;
   pGeometry->FindGirderLine(::GetGirderSegmentLineID(segmentKey), &girderLine);
   CComPtr<IDirection> direction, normal;
   girderLine->get_Direction(&direction);
   direction->Increment(CComVariant(PI_OVER_2), &normal);

   std::array<CComPtr<IPoint2d>, 2> points;
   for (const auto end : { etStart, etEnd })
   {
      const auto width = segment.CreateGirderSection(end == etStart ? 0.0 : segment.GetLength(), end == etStart ? Bias::Right : Bias::Left)->GetTopWidth();
      CComPtr<IPoint2d> center;
      girderLine->get_PierPoint(end, &center);
      pLocate->ByDistDir(center, isLeft ? width.Left : -width.Right, CComVariant(normal), 0.0, &points[end]);
   }
   CComPtr<IPathSegment> edge;
   edge.CoCreateInstance(CLSID_PathSegment);
   edge->ThroughPoints(points[etStart], points[etEnd]);
   pPath->Add(CComQIPtr<IPathElement>(edge));
}
