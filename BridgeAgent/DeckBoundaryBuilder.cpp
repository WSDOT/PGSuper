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
#include <CoordGeom/CoordGeom.h>
#include <array>

using WBFL::COGO::EndType;
using WBFL::COGO::SideType;
using WBFL::COGO::TransverseEdgeType;

namespace
{
   constexpr IDType LeftEdgeID = -500;
   constexpr IDType RightEdgeID = -501;
}

CDeckBoundaryBuilder::CDeckBoundaryBuilder(const CBridgeDescription2& bridgeDesc, const WBFL::GenericBridge::Bridge& bridge) : m_BridgeDesc(bridgeDesc), m_Bridge(bridge)
{
}

void CDeckBoundaryBuilder::AddBoundary(WBFL::COGO::BridgeFramingGeometry& geometry) const
{
   const auto& deck = *m_BridgeDesc.GetDeckDescription();
   if (!IsAdjustableWidthDeck(deck.GetDeckType()))
   {
      auto left = WBFL::COGO::Path::Create();
      auto right = WBFL::COGO::Path::Create();
      for (GroupIndexType grpIdx = 0; grpIdx < m_BridgeDesc.GetGirderGroupCount(); grpIdx++)
      {
         const auto& group = *m_BridgeDesc.GetGirderGroup(grpIdx);
         for (SegmentIndexType segIdx = 0; segIdx < group.GetGirder(0)->GetSegmentCount(); segIdx++)
         {
            AddGirderEdge(geometry, CSegmentKey(grpIdx, 0, segIdx), true, *left);
            AddGirderEdge(geometry, CSegmentKey(grpIdx, group.GetGirderCount() - 1, segIdx), false, *right);
         }
      }
      AddEdges(geometry, left, right);
   }
   else if (deck.DeckEdgePoints.size() == 1)
   {
      AddParallelEdges(geometry);
   }
   else
   {
      const auto [left, right] = CDeckEdgeBuilder().BuildDeckEdges(&m_BridgeDesc, geometry.GetBridgeAlignment());
      AddEdges(geometry, left, right);
   }

   auto factory = std::make_shared<WBFL::COGO::SimpleDeckBoundaryFactory>();
   factory->SetTransverseEdgeID(EndType::Start, ::GetPierLineID(0));
   factory->SetTransverseEdgeType(EndType::Start, TransverseEdgeType::Pier);
   factory->SetTransverseEdgeID(EndType::End, ::GetPierLineID(m_BridgeDesc.GetPierCount() - 1));
   factory->SetTransverseEdgeType(EndType::End, TransverseEdgeType::Pier);
   factory->SetEdgeID(SideType::Left, LeftEdgeID);
   factory->SetEdgeID(SideType::Right, RightEdgeID);
   geometry.SetDeckBoundaryFactory(factory);
}

// The edges are parallel to the alignment
void CDeckBoundaryBuilder::AddParallelEdges(WBFL::COGO::BridgeFramingGeometry& geometry) const
{
   const auto& point = m_BridgeDesc.GetDeckDescription()->DeckEdgePoints.front();
   const Float64 origin = point.MeasurementType == pgsTypes::omtAlignment ? 0.0 : m_BridgeDesc.GetAlignmentOffset(); // or measured from the bridge line
   for (const auto& [id, offset] : { std::make_pair(LeftEdgeID, origin - point.LeftEdge), std::make_pair(RightEdgeID, origin + point.RightEdge) })
   {
      auto factory = std::make_shared<WBFL::COGO::AlignmentOffsetLayoutLineFactory>();
      factory->SetAlignmentID(geometry.GetBridgeAlignmentID());
      factory->SetLayoutLineID(id);
      factory->SetOffset(offset);
      geometry.AddLayoutLineFactory(factory);
   }
}

void CDeckBoundaryBuilder::AddEdges(WBFL::COGO::BridgeFramingGeometry& geometry, std::shared_ptr<WBFL::COGO::Path> left, std::shared_ptr<WBFL::COGO::Path> right) const
{
   auto factory = std::make_shared<WBFL::COGO::SimpleLayoutLineFactory>();
   factory->AddPath(LeftEdgeID, left);
   factory->AddPath(RightEdgeID, right);
   geometry.AddLayoutLineFactory(factory);
}

// The edge is straight between the ends of a segment
void CDeckBoundaryBuilder::AddGirderEdge(WBFL::COGO::BridgeFramingGeometry& geometry, const CSegmentKey& segmentKey, bool isLeft, WBFL::COGO::Path& path) const
{
   using Bias = WBFL::GenericBridge::SectionBias;
   const auto& segment = m_Bridge.GetMember(::GetSuperstructureMemberID(segmentKey)).GetSegment(segmentKey.segmentIndex);
   const auto girderLine = geometry.FindGirderLine(::GetGirderSegmentLineID(segmentKey));
   const auto normal = girderLine->GetDirection().IncrementBy(PI_OVER_2);

   std::array<WBFL::Geometry::Point2d, 2> points;
   for (const auto end : { EndType::Start, EndType::End })
   {
      const auto isStart = end == EndType::Start;
      const auto width = segment.CreateGirderSection(isStart ? 0.0 : segment.GetLength(), isStart ? Bias::Right : Bias::Left)->GetTopWidth();
      points[+end] = WBFL::COGO::COGO::LocateByDistanceAndDirection(girderLine->GetPierPoint(end), isLeft ? width.Left : -width.Right, normal, 0.0);
   }
   path.AddPathElement(WBFL::COGO::PathSegment::Create(points[+EndType::Start], points[+EndType::End]));
}
