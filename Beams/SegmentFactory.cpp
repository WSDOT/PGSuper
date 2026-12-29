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

// AgeAdjustedMaterial.h : Declaration of the CAgeAdjustedMaterial

#include "stdafx.h"
#include <Beams/SegmentFactory.h>

#include <AgentTools.h>
#include <IFace/Bridge.h>
#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/GirderLibraryEntry.h>
#include <PsgLib/GirderGroupData.h>
#include <PsgLib/PrecastSegmentData.h>
#include <PsgLib/SplicedGirderData.h>
#include <System/Checks.h>
#include <array>

using namespace PGS::Beams;
using namespace WBFL::GenericBridge;

namespace
{
   DepthVariation::Type GetVariationType(pgsTypes::SegmentVariationType type)
   {
      switch (type)
      {
      case pgsTypes::svtLinear: return DepthVariation::Type::Linear;
      case pgsTypes::svtParabolic: return DepthVariation::Type::Parabolic;
      case pgsTypes::svtDoubleLinear: return DepthVariation::Type::DoubleLinear;
      case pgsTypes::svtDoubleParabolic: return DepthVariation::Type::DoubleParabolic;
      default: return DepthVariation::Type::None;
      }
   }

   EndBlocks::Block CreateEndBlock(const CPrecastSegmentData& segment, pgsTypes::MemberEndType end)
   {
      return { segment.EndBlockLength[end], segment.EndBlockTransitionLength[end], segment.EndBlockWidth[end] };
   }
}

const BeamFactory::Dimensions& PGS::Beams::GetGirderDimensions(const BeamFactory::SegmentDescription& description)
{
   PRECONDITION_NOT_NULL(description.pSegment);
   return description.pSegment->GetGirder()->GetGirderLibraryEntry()->GetDimensions();
}

const SegmentLayout& PGS::Beams::GetSegmentLayout(const BeamFactory::SegmentDescription& description)
{
   PRECONDITION_NOT_NULL(description.pSegment);
   const auto segIdx = description.pSegment->GetIndex();
   PRECONDITION_INDEX(segIdx, description.Layouts.size());
   return description.Layouts[segIdx];
}

bool PGS::Beams::IsLeftExterior(const BeamFactory::SegmentDescription& description)
{
   PRECONDITION_NOT_NULL(description.pSegment);
   return description.pSegment->GetSegmentKey().girderIndex == 0;
}

bool PGS::Beams::IsRightExterior(const BeamFactory::SegmentDescription& description)
{
   PRECONDITION_NOT_NULL(description.pSegment);
   return description.pSegment->GetSegmentKey().girderIndex == description.pSegment->GetGirder()->GetGirderGroup()->GetGirderCount() - 1;
}

std::unique_ptr<GirderSegment> PGS::Beams::CreatePrismaticSegment(const BeamFactory& factory, std::shared_ptr<WBFL::EAF::Broker> pBroker, const BeamFactory::SegmentDescription& description)
{
   const auto section = factory.CreateGirderSection(pBroker, GetGirderDimensions(description), -1, -1);
   return std::make_unique<PrismaticSegment>(GetSegmentLayout(description), *section, description.Material);
}

std::shared_ptr<const SplicedGirderProfile> PGS::Beams::CreateGirderProfile(const BeamFactory::SegmentDescription& description)
{
   PRECONDITION_NOT_NULL(description.pSegment);
   const auto* pGirder = description.pSegment->GetGirder();
   const auto nSegments = pGirder->GetSegmentCount();
   PRECONDITION(description.Layouts.size() == nSegments);

   std::vector<SplicedGirderProfile::Segment> segments;
   for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
   {
      // the segment can be a proposed change that isn't in its girder yet
      const auto* pSegment = segIdx == description.pSegment->GetIndex() ? description.pSegment : pGirder->GetSegment(segIdx);
      const auto createZone = [&](pgsTypes::SegmentZoneType zone)
      {
         DepthVariation::Zone result;
         pSegment->GetVariationParameters(zone, false, &result.Length, &result.Height, &result.BottomFlangeDepth);
         return result;
      };
      DepthVariation depth{ GetVariationType(pSegment->GetVariationType()), createZone(pgsTypes::sztLeftPrismatic), createZone(pgsTypes::sztLeftTapered), createZone(pgsTypes::sztRightTapered), createZone(pgsTypes::sztRightPrismatic) };
      segments.push_back({ description.Layouts[segIdx], depth });
   }
   return std::make_shared<SplicedGirderProfile>(std::move(segments));
}

std::unique_ptr<GirderSegment> PGS::Beams::CreateSplicedSegment(const BeamFactory& factory, std::shared_ptr<WBFL::EAF::Broker> pBroker, const BeamFactory::SegmentDescription& description)
{
   const auto section = factory.CreateGirderSection(pBroker, GetGirderDimensions(description), -1, -1);
   const auto& input = *description.pSegment;
   const EndBlocks endBlocks{ CreateEndBlock(input, pgsTypes::metStart), CreateEndBlock(input, pgsTypes::metEnd) };
   auto segment = std::make_unique<SplicedGirderSegment>(*section, description.Material, CreateGirderProfile(description), input.GetIndex(), endBlocks);
   segment->SetClosureJointMaterials(description.StartClosureMaterial, description.EndClosureMaterial);
   const bool canThickenWeb = dynamic_cast<const WidenableWebSection*>(section.get()) != nullptr; // the input is ignored for other sections
   if (description.InteriorPierLocation && canThickenWeb)
   {
      segment->SetWebThickening(WebThickening{ *description.InteriorPierLocation, input.WebThickeningWidth, input.WebThickeningLength, input.WebThickeningTransitionLength });
   }
   return segment;
}

namespace
{
   using ZoneValues = std::array<Float64, 4>; // one for each pgsTypes::SegmentZoneType

   /// A line or a parabola from one point to another. A parabola is level where the depth is the least.
   Float64 Interpolate(Float64 x, const WBFL::Geometry::Point2d& left, const WBFL::Geometry::Point2d& right, bool isParabola)
   {
      const Float64 length = right.X() - left.X();
      const bool isLevelAtLeft = left.Y() < right.Y();
      if (IsZero(length)) return isParabola && !isLevelAtLeft ? right.Y() : left.Y();

      const Float64 fraction = (x - left.X()) / length;
      const Float64 rise = right.Y() - left.Y();
      if (!isParabola) return left.Y() + rise * fraction;
      return isLevelAtLeft ? left.Y() + rise * fraction * fraction : right.Y() - rise * (1 - fraction) * (1 - fraction);
   }

   /// @param X ends of the zones, from the start of the segment
   /// @param Y depths there. They are zero for a tapered zone that isn't used.
   Float64 GetDepth(Float64 Xs, const ZoneValues& X, const ZoneValues& Y, bool isParabola)
   {
      const auto point = [&](pgsTypes::SegmentZoneType zone) { return WBFL::Geometry::Point2d(X[zone], Y[zone]); };
      if (Xs < X[pgsTypes::sztLeftPrismatic]) return Y[pgsTypes::sztLeftPrismatic];
      if (X[pgsTypes::sztRightPrismatic] < Xs) return Y[pgsTypes::sztRightPrismatic];

      const bool hasLeftTaper = Y[pgsTypes::sztLeftTapered] != 0.0;
      const bool hasRightTaper = Y[pgsTypes::sztRightTapered] != 0.0;
      if (Xs <= X[pgsTypes::sztLeftTapered] || X[pgsTypes::sztRightTapered] <= Xs)
      {
         // in the tapered zones, or on the one curve between the prismatic zones
         if (!hasLeftTaper && !hasRightTaper) return Interpolate(Xs, point(pgsTypes::sztLeftPrismatic), point(pgsTypes::sztRightPrismatic), isParabola);
         if (Xs <= X[pgsTypes::sztLeftTapered]) return hasLeftTaper ? Interpolate(Xs, point(pgsTypes::sztLeftPrismatic), point(pgsTypes::sztLeftTapered), isParabola) : Y[pgsTypes::sztLeftPrismatic];
         return hasRightTaper ? Interpolate(Xs, point(pgsTypes::sztRightTapered), point(pgsTypes::sztRightPrismatic), isParabola) : Y[pgsTypes::sztRightPrismatic];
      }
      return Interpolate(Xs, { X[pgsTypes::sztLeftTapered], hasLeftTaper ? Y[pgsTypes::sztLeftTapered] : Y[pgsTypes::sztLeftPrismatic] }, { X[pgsTypes::sztRightTapered], hasRightTaper ? Y[pgsTypes::sztRightTapered] : Y[pgsTypes::sztRightPrismatic] }, false);
   }

   template <typename GetZoneDepth>
   Float64 GetDepth(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData& segment, Float64 Xs, GetZoneDepth getZoneDepth)
   {
      GET_IFACE2(pBroker, IBridge, pBridge);
      ZoneValues X, Y;
      pBridge->ResolveSegmentVariation(&segment, X);
      for (const auto zone : { pgsTypes::sztLeftPrismatic, pgsTypes::sztLeftTapered, pgsTypes::sztRightTapered, pgsTypes::sztRightPrismatic }) Y[zone] = getZoneDepth(zone);
      return GetDepth(Xs, X, Y, IsParabolicVariation(segment.GetVariationType()));
   }
}

Float64 PGS::Beams::GetSegmentHeight(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData& segment, Float64 Xs)
{
   return GetDepth(pBroker, segment, Xs, [&](pgsTypes::SegmentZoneType zone) { return segment.GetVariationHeight(zone); });
}

Float64 PGS::Beams::GetSegmentBottomFlangeDepth(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CPrecastSegmentData& segment, Float64 Xs)
{
   return GetDepth(pBroker, segment, Xs, [&](pgsTypes::SegmentZoneType zone) { return segment.GetVariationBottomFlangeDepth(zone); });
}

void PGS::Beams::SetSectionDepths(VariableDepthSection& section, Float64 overallHeight, Float64 bottomFlangeDepth)
{
   section.SetDepths(overallHeight, (std::max)(0.0, bottomFlangeDepth));
}
