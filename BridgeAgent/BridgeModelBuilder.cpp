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
#include <PsgLib/PGSExceptions.h>
#include "BridgeModelBuilder.h"
#include "BridgeHelpers.h"
#include "CalculatedMaterial.h"
#include "DeckCastingRegions.h"
#include "GirderReinforcementBuilder.h"
#include "IntervalManager.h"
#include "TendonBuilder.h"

#include <Beams/Helper.h>
#include <AgentTools.h>
#include <EAF/Broker.h>
#include <EAF/EAFUtilities.h>
#include <IFace/Bridge.h>
#include <IFace/Intervals.h>
#include <IFace/PointOfInterest.h>
#include <IFace/Project.h>
#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/CastDeckActivity.h>
#include <PsgLib/GirderLabel.h>
#include <PsgLib/GirderLibraryEntry.h>
#include <PsgLib/RailingSystem.h>
#include <PsgLib/SpanData2.h>
#include <PsgLib/TimelineEvent.h>
#include <PsgLib/TimelineManager.h>
#include <PsgLib/TrafficBarrierEntry.h>
#include <LRFD/RebarPool.h>
#include <PGSuperTypes.h>
#include <System/Checks.h>
#include <WBFLGeometry/GeomHelpers.h>

namespace Native = WBFL::GenericBridge; // the classes of the COM library have the same names

namespace
{
   Native::BridgeSide GetBridgeSide(pgsTypes::TrafficBarrierOrientation side)
   {
      return side == pgsTypes::tboLeft ? Native::BridgeSide::Left : Native::BridgeSide::Right;
   }

   Native::CastDeck::Overhang::Taper GetTaper(pgsTypes::DeckOverhangTaper taper)
   {
      switch (taper)
      {
      case pgsTypes::dotTopTopFlange: return Native::CastDeck::Overhang::Taper::TopOfTopFlange;
      case pgsTypes::dotBottomTopFlange: return Native::CastDeck::Overhang::Taper::BottomOfTopFlange;
      default: return Native::CastDeck::Overhang::Taper::None;
      }
   }

   const CCastDeckActivity& GetCastDeckActivity(const CBridgeDescription2& bridgeDesc)
   {
      const auto* pTimelineMgr = bridgeDesc.GetTimelineManager();
      const auto eventIdx = pTimelineMgr->GetCastDeckEventIndex();
      PRECONDITIONX(eventIdx != INVALID_INDEX, _T("the timeline doesn't have an event to cast the deck"));
      return pTimelineMgr->GetEventByIndex(eventIdx)->GetCastDeckActivity();
   }
}

namespace
{
   // Lengths along a girder, from the bridge
   class CGirderLayout : public CTendonBuilder::IGirderLayout
   {
   public:
      CGirderLayout(std::shared_ptr<IBridge> pBridge, const CGirderKey& girderKey) : m_pBridge(std::move(pBridge)), m_GirderKey(girderKey) {}

      Float64 GetGirderLength() const override { return m_pBridge->GetGirderLength(m_GirderKey); }
      Float64 GetSpanLength(SpanIndexType spanIdx) const override { return m_pBridge->GetSpanLength(spanIdx, m_GirderKey.girderIndex); }

      std::pair<SpanIndexType, SpanIndexType> GetSpans() const override
      {
         SpanIndexType firstSpanIdx, lastSpanIdx;
         m_pBridge->GetGirderGroupSpans(m_GirderKey.groupIndex, &firstSpanIdx, &lastSpanIdx);
         return { firstSpanIdx, lastSpanIdx };
      }

      Float64 GetEndDistance(SegmentIndexType segIdx, pgsTypes::MemberEndType end) const override
      {
         const CSegmentKey segmentKey(m_GirderKey, segIdx);
         return end == pgsTypes::metStart ? m_pBridge->GetSegmentStartEndDistance(segmentKey) : m_pBridge->GetSegmentEndEndDistance(segmentKey);
      }

      Float64 GetBearingOffset(SegmentIndexType segIdx, pgsTypes::MemberEndType end) const override
      {
         const CSegmentKey segmentKey(m_GirderKey, segIdx);
         return end == pgsTypes::metStart ? m_pBridge->GetSegmentStartBearingOffset(segmentKey) : m_pBridge->GetSegmentEndBearingOffset(segmentKey);
      }

      std::pair<SegmentIndexType, SegmentIndexType> GetSegmentsAtPier(PierIndexType pierIdx) const override
      {
         CSegmentKey back, ahead;
         m_pBridge->GetSegmentsAtPier(pierIdx, m_GirderKey.girderIndex, &back, &ahead);
         return { back.segmentIndex, ahead.segmentIndex };
      }

   private:
      std::shared_ptr<IBridge> m_pBridge;
      CGirderKey m_GirderKey;
   };
}

CBridgeModelBuilder::CBridgeModelBuilder(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CBridgeDescription2& bridgeDesc, const CIntervalManager& intervals) :
   m_pBroker(std::move(pBroker)), m_BridgeDesc(bridgeDesc), m_Intervals(intervals)
{
   GET_IFACE2(m_pBroker, IMaterials, pMaterials);
   m_pMaterials = pMaterials;
   GET_IFACE2(m_pBroker, ILossParameters, pLossParameters);
   m_IsTimeStepAnalysis = pLossParameters->GetLossMethod() == PrestressLossCriteria::LossMethodType::TIME_STEP;
}

void CBridgeModelBuilder::SetReportProblem(ReportProblem report)
{
   m_Report = std::move(report);
}

std::unique_ptr<Native::Bridge> CBridgeModelBuilder::CreateBridge(std::shared_ptr<const WBFL::COGO::BridgeFramingGeometry> geometry, const GirderOrientationCollection& orientations) const
{
   auto bridge = std::make_unique<Native::Bridge>(std::move(geometry));
   for (GroupIndexType grpIdx = 0; grpIdx < m_BridgeDesc.GetGirderGroupCount(); grpIdx++)
      for (GirderIndexType gdrIdx = 0; gdrIdx < m_BridgeDesc.GetGirderGroup(grpIdx)->GetGirderCount(); gdrIdx++)
         AddGirder(*bridge, CGirderKey(grpIdx, gdrIdx), orientations);
   SetSurface(*bridge);
   return bridge;
}

void CBridgeModelBuilder::AddDeck(Native::Bridge& bridge) const
{
   bridge.SetDeck(CreateDeck());
   bridge.SetRailingSystem(Native::BridgeSide::Left, CreateRailingSystem(*m_BridgeDesc.GetLeftRailingSystem(), pgsTypes::tboLeft));
   bridge.SetRailingSystem(Native::BridgeSide::Right, CreateRailingSystem(*m_BridgeDesc.GetRightRailingSystem(), pgsTypes::tboRight));
}

// The length of each segment of a girder and the distances from its supports to its ends
static std::vector<Native::SegmentLayout> GetSegmentLayouts(const WBFL::COGO::BridgeFramingGeometry& geometry, const CGirderKey& girderKey, SegmentIndexType nSegments)
{
   std::vector<Native::SegmentLayout> layouts;
   for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
   {
      const auto girderLine = geometry.FindGirderLine(::GetGirderSegmentLineID(CSegmentKey(girderKey, segIdx)));
      const auto get_offset = [&](WBFL::COGO::EndType end) { return girderLine->GetBearingOffset(end) - girderLine->GetEndDistance(end); };
      layouts.push_back({ girderLine->GetLayoutLength(), get_offset(WBFL::COGO::EndType::Start), get_offset(WBFL::COGO::EndType::End) });
   }
   return layouts;
}

std::unique_ptr<Native::GirderSegment> CBridgeModelBuilder::CreateProposedSegment(const CPrecastSegmentData& segment, const WBFL::COGO::BridgeFramingGeometry& geometry) const
{
   return CreateSegment(segment, GetSegmentLayouts(geometry, segment.GetSegmentKey(), segment.GetGirder()->GetSegmentCount()));
}

void CBridgeModelBuilder::AddGirder(Native::Bridge& bridge, const CGirderKey& girderKey, const GirderOrientationCollection& orientations) const
{
   const auto* pGroup = m_BridgeDesc.GetGirderGroup(girderKey.groupIndex);
   const auto* pGirder = pGroup->GetGirder(girderKey.girderIndex);
   const auto nSegments = pGirder->GetSegmentCount();

   std::vector<IDType> girderLineIDs;
   for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++) girderLineIDs.push_back(::GetGirderSegmentLineID(CSegmentKey(girderKey, segIdx)));
   const auto layouts = GetSegmentLayouts(bridge.GetGeometry(), girderKey, nSegments);

   IDType leftID, memberID, rightID;
   ::GetSuperstructureMemberIDs(girderKey.groupIndex, girderKey.girderIndex, pGroup->GetGirderCount(), &leftID, &memberID, &rightID);
   auto member = std::make_unique<Native::SuperstructureMember>(memberID, leftID, rightID);
   for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
   {
      const auto& input = *pGirder->GetSegment(segIdx);
      auto segment = CreateSegment(input, layouts);
      segment->SetPrecamber(input.Precamber);
      const auto orientation = orientations.find(CSegmentKey(girderKey, segIdx));
      PRECONDITION_FOUND(orientation != orientations.end(), segIdx);
      segment->SetOrientation(orientation->second.m_Orientation);
      member->AddSegment(std::move(segment));
   }

   const CGirderReinforcementBuilder reinforcementBuilder(*pGirder, *member);
   GET_IFACE2(m_pBroker, IBridge, pBridge);
   const CGirderLayout girderLayout(pBridge, girderKey);
   CTendonBuilder tendonBuilder(girderLayout, *pGirder, *member, {
      [&](DuctIndexType tendonIdx) { return m_Intervals.GetStressGirderTendonInterval(girderKey, tendonIdx); },
      [&](SegmentIndexType segIdx) { return m_Intervals.GetStressSegmentTendonInterval(CSegmentKey(girderKey, segIdx)); } });
   if (m_Report) tendonBuilder.SetReportProblem([&](const std::_tstring& message, bool isError) { m_Report(girderKey, std::_tstring(LABEL_GIRDER(girderKey)) + _T(", ") + message, isError); });
   for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
   {
      const CSegmentKey segmentKey(girderKey, segIdx);
      const bool hasClosureJoint = pGirder->GetSegment(segIdx)->GetClosureJoint(pgsTypes::metEnd) != nullptr;
      auto reinforcement = reinforcementBuilder.CreateReinforcement(segIdx, { m_Intervals.GetStressStrandInterval(segmentKey), m_Intervals.GetPrestressReleaseInterval(segmentKey),
         m_Intervals.GetLiftingInterval(segmentKey), m_Intervals.GetHaulingInterval(segmentKey), m_Intervals.GetTemporaryStrandRemovalInterval(segmentKey),
         hasClosureJoint ? m_Intervals.GetCastClosureInterval(segmentKey) : INVALID_INDEX });
      reinforcement.Tendons = tendonBuilder.CreateSegmentTendons(*pGirder->GetSegment(segIdx));
      member->SetReinforcement(segIdx, std::move(reinforcement));
   }
   for (auto& tendon : tendonBuilder.CreateGirderTendons()) member->AddTendon(std::move(tendon));
   bridge.AddMember(std::move(member), std::move(girderLineIDs));
}

std::unique_ptr<Native::GirderSegment> CBridgeModelBuilder::CreateSegment(const CPrecastSegmentData& segment, const std::vector<Native::SegmentLayout>& layouts) const
{
   const auto& segmentKey = segment.GetSegmentKey();
   const auto factory = segment.GetGirder()->GetGirderLibraryEntry()->GetBeamFactory();
   PGS::Beams::BeamFactory::SegmentDescription description;
   description.pSegment = &segment;
   description.Layouts = layouts;
   description.Material = CreateSegmentMaterial(segmentKey, factory->UseAgeAdjustedMaterial());
   description.LongitudinalJointMaterial = CreateLongitudinalJointMaterial();
   description.StartClosureMaterial = CreateClosureMaterial(segment, pgsTypes::metStart);
   description.EndClosureMaterial = CreateClosureMaterial(segment, pgsTypes::metEnd);

   GET_IFACE2(m_pBroker, IBridge, pBridge);
   const auto& layout = layouts[segmentKey.segmentIndex];
   const Float64 Xpier = PGS::Beams::GetWebThickeningPierLocation(pBridge, segmentKey, layout.Length - layout.StartOffset - layout.EndOffset);
   if (0.0 < Xpier) description.InteriorPierLocation = Xpier;
   return factory->CreateSegment(m_pBroker, description);
}

CBridgeModelBuilder::MaterialPtr CBridgeModelBuilder::CreateSegmentMaterial(const CSegmentKey& segmentKey, bool isAgeAdjusted) const
{
   const auto isTimeStep = m_IsTimeStepAnalysis && isAgeAdjusted;
   return std::make_shared<CCalculatedMaterial>(
      [=, materials = m_pMaterials](IntervalIndexType intervalIdx) { return isTimeStep ? materials.lock()->GetSegmentAgeAdjustedEc(segmentKey, intervalIdx) : materials.lock()->GetSegmentEc(segmentKey, intervalIdx); },
      [=, materials = m_pMaterials](IntervalIndexType intervalIdx) { return materials.lock()->GetSegmentWeightDensity(segmentKey, intervalIdx); });
}

// A joint that isn't structural only has a shape
CBridgeModelBuilder::MaterialPtr CBridgeModelBuilder::CreateLongitudinalJointMaterial() const
{
   if (m_IsTimeStepAnalysis && !m_BridgeDesc.HasStructuralLongitudinalJoints())
   {
      const auto zero = [](IntervalIndexType) { return 0.0; };
      return std::make_shared<CCalculatedMaterial>(zero, zero);
   }
   return std::make_shared<CCalculatedMaterial>(
      [isTimeStep = m_IsTimeStepAnalysis, materials = m_pMaterials](IntervalIndexType intervalIdx) { return isTimeStep ? materials.lock()->GetLongitudinalJointAgeAdjustedEc(intervalIdx) : materials.lock()->GetLongitudinalJointEc(intervalIdx); },
      [materials = m_pMaterials](IntervalIndexType intervalIdx) { return materials.lock()->GetLongitudinalJointWeightDensity(intervalIdx); });
}

// Beside a segment there is a closure joint, or a diaphragm between two girder groups that is cast with the deck, or nothing.
// The diaphragm has the deck concrete, so there is nothing if the bridge has no deck.
CBridgeModelBuilder::MaterialPtr CBridgeModelBuilder::CreateClosureMaterial(const CPrecastSegmentData& segment, pgsTypes::MemberEndType end) const
{
   const bool isStart = end == pgsTypes::metStart;
   if (segment.GetClosureJoint(end))
   {
      CClosureKey closureKey(segment.GetSegmentKey());
      if (isStart) closureKey.segmentIndex--; // a closure joint has the key of the segment before it
      return std::make_shared<CCalculatedMaterial>(
         [=, materials = m_pMaterials](IntervalIndexType intervalIdx) { return materials.lock()->GetClosureJointAgeAdjustedEc(closureKey, intervalIdx); },
         [=, materials = m_pMaterials](IntervalIndexType intervalIdx) { return materials.lock()->GetClosureJointWeightDensity(closureKey, intervalIdx); });
   }

   const auto* pGroup = segment.GetGirder()->GetGirderGroup();
   const bool isDiaphragm = isStart ? segment.GetPrevSegment() == nullptr && pGroup->GetPrevGirderGroup() : segment.GetNextSegment() == nullptr && pGroup->GetNextGirderGroup();
   if (!isDiaphragm) return nullptr;

   const auto piers = segment.GetPiers();
   const PierIndexType pierIdx = (isStart ? piers.front() : piers.back())->GetIndex();
   const auto regionIdx = FindDiaphragmCastingRegion(*m_BridgeDesc.GetTimelineManager(), pierIdx, isStart ? pierIdx : pierIdx - 1);
   return regionIdx ? CreateDeckMaterial(*regionIdx, true) : nullptr; // a bridge without a deck doesn't have the material
}

void CBridgeModelBuilder::SetSurface(Native::Bridge& bridge) const
{
   const auto& deck = *m_BridgeDesc.GetDeckDescription();
   const bool hasOverlay = deck.WearingSurface == pgsTypes::wstOverlay || deck.WearingSurface == pgsTypes::wstFutureOverlay;
   const auto overlayIntervalIdx = m_Intervals.GetOverlayInterval();

   // an overlay that comes after live load is a future overlay
   const bool isFutureOverlay = deck.WearingSurface == pgsTypes::wstFutureOverlay || (deck.WearingSurface == pgsTypes::wstOverlay && m_Intervals.GetLiveLoadInterval() < overlayIntervalIdx);
   GET_IFACE2(m_pBroker, IIntervals, pIntervals);
   if (deck.WearingSurface == pgsTypes::wstSacrificialDepth || isFutureOverlay) bridge.SetSacrificialDepth({ deck.SacrificialDepth, pIntervals->GetLastCompositeInterval() });
   if (!hasOverlay) return;

   if (deck.bInputAsDepthAndDensity)
   {
      bridge.SetWearingSurface({ deck.OverlayDepth, deck.OverlayDensity, overlayIntervalIdx });
      return;
   }
   // The depth isn't given. Estimate it for a density of 140 pcf.
   const Float64 density = WBFL::Units::ConvertToSysUnits(140.0, WBFL::Units::Measure::LbfPerFeet3);
   const Float64 depth = deck.OverlayWeight / WBFL::Units::System::GetGravitationalAcceleration() / density;
   bridge.SetWearingSurface({ depth, density, overlayIntervalIdx });
}

std::shared_ptr<const Native::BridgeDeck> CBridgeModelBuilder::CreateDeck() const
{
   const auto& input = *m_BridgeDesc.GetDeckDescription();
   const auto type = input.GetDeckType();
   if (type == pgsTypes::sdtNone) return nullptr;
   if (IsOverlayDeck(type))
   {
      auto deck = std::make_shared<Native::OverlaySlab>(input.GrossDepth, CreateDeckMaterial(0, m_IsTimeStepAnalysis));
      deck->SetComposite(type == pgsTypes::sdtCompositeOverlay);
      AddDeckRebar(*deck);
      return deck;
   }

   std::shared_ptr<Native::CastDeck> deck;
   if (type == pgsTypes::sdtCompositeSIP) deck = std::make_shared<Native::PrecastSlab>(input.PanelDepth, input.GrossDepth); // the gross depth is only the cast part
   else deck = std::make_shared<Native::CastSlab>(input.GrossDepth);
   deck->SetOverhang(Native::BridgeSide::Left, { input.OverhangEdgeDepth[pgsTypes::stLeft], GetTaper(input.OverhangTaper[pgsTypes::stLeft]) });
   deck->SetOverhang(Native::BridgeSide::Right, { input.OverhangEdgeDepth[pgsTypes::stRight], GetTaper(input.OverhangTaper[pgsTypes::stRight]) });
   const bool isParallel = GetCastDeckActivity(m_BridgeDesc).GetDeckCastingRegionBoundary() == pgsTypes::dcrbParallelToPier;
   deck->SetCastingRegions(isParallel ? Native::CastingRegionBoundary::ParallelToPiers : Native::CastingRegionBoundary::NormalToAlignment, CreateCastingRegions());
   AddDeckRebar(*deck);
   return deck;
}

void CBridgeModelBuilder::AddDeckRebar(Native::BridgeDeck& deck) const
{
   using Size = WBFL::Materials::Rebar::Size;
   const auto& input = *m_BridgeDesc.GetDeckDescription();
   const auto& rebar = input.DeckRebarData;
   const auto intervalIdx = m_Intervals.GetFirstCompositeDeckInterval(); // the bars work together with the concrete after it is cured
   const auto* pPool = WBFL::LRFD::RebarPool::GetInstance();

   // the bars, and the area that is given in addition to them
   const auto create_patterns = [&](auto type, auto grade, Size size, Float64 spacing, Float64 area, bool isTop)
   {
      std::vector<Native::DeckRebarPattern> patterns;
      const auto get_location = [&](Float64 diameter) { return isTop ? deck.GetGrossDepth() - rebar.TopCover - diameter / 2 : rebar.BottomCover + diameter / 2; };
      if (size != Size::bsNone)
      {
         // The Status Center lists this problem of the input, too
         if (spacing <= 0.0) PGS_THROW_UNWIND(ModelHasErrors, _T("The spacing of the deck reinforcement must be greater than zero."));
         const auto bar = std::make_shared<Native::Rebar>(*pPool->GetRebar(type, grade, size), intervalIdx);
         patterns.push_back({ bar, spacing, get_location(bar->GetNominalDiameter()) });
      }
      if (!IsZero(area))
      {
         const auto bar = std::make_shared<Native::Rebar>(Native::Rebar::CreateLumpSum(*pPool->GetRebar(type, grade, Size::bs3), area, intervalIdx));
         patterns.push_back({ bar, 1.0, get_location(0.0), true }); // the spacing isn't used
      }
      return patterns;
   };

   auto patterns = create_patterns(rebar.TopRebarType, rebar.TopRebarGrade, rebar.TopRebarSize, rebar.TopSpacing, rebar.TopLumpSum, true);
   if (input.GetDeckType() != pgsTypes::sdtCompositeSIP) // the bottom bars are in the panels
   {
      const auto bottom = create_patterns(rebar.BottomRebarType, rebar.BottomRebarGrade, rebar.BottomRebarSize, rebar.BottomSpacing, rebar.BottomLumpSum, false);
      patterns.insert(patterns.end(), bottom.begin(), bottom.end());
   }
   deck.AddRebar(Native::DeckRebar(patterns));

   for (const auto& bars : rebar.NegMomentRebar)
   {
      deck.AddRebar(Native::DeckRebar(create_patterns(bars.RebarType, bars.RebarGrade, bars.RebarSize, bars.Spacing, bars.LumpSum, bars.Mat == CDeckRebarData::TopMat),
         { ::GetPierLineID(bars.PierIdx), bars.LeftCutoff, bars.RightCutoff }));
   }
}

CBridgeModelBuilder::MaterialPtr CBridgeModelBuilder::CreateDeckMaterial(IndexType regionIdx, bool isAgeAdjusted) const
{
   return std::make_shared<CCalculatedMaterial>(
      [=, materials = m_pMaterials](IntervalIndexType intervalIdx) { return isAgeAdjusted ? materials.lock()->GetDeckAgeAdjustedEc(regionIdx, intervalIdx) : materials.lock()->GetDeckEc(regionIdx, intervalIdx); },
      [=, materials = m_pMaterials](IntervalIndexType intervalIdx) { return materials.lock()->GetDeckWeightDensity(regionIdx, intervalIdx); });
}

std::vector<Native::CastingRegion> CBridgeModelBuilder::CreateCastingRegions() const
{
   GET_IFACE2(m_pBroker, IBridge, pBridge);
   const auto nRegions = GetCastDeckActivity(m_BridgeDesc).GetCastingRegions().size();
   std::vector<Native::CastingRegion> regions;
   for (IndexType regionIdx = 0; regionIdx < nRegions; regionIdx++)
   {
      PierIndexType startPierIdx, endPierIdx;
      Float64 Xstart, Xend;
      CCastingRegion::RegionType type;
      IndexType sequenceIdx;
      pBridge->GetDeckCastingRegionLimits(regionIdx, &startPierIdx, &Xstart, &endPierIdx, &Xend, &type, &sequenceIdx, nullptr);
      regions.push_back({ ::GetPierLineID(startPierIdx), Xstart, ::GetPierLineID(endPierIdx), Xend, CreateDeckMaterial(regionIdx, m_IsTimeStepAnalysis) });
   }
   return regions;
}

namespace
{
   // The Status Center lists the entries that are missing in the library. The bridge can't be modeled until the barrier is changed.
   const TrafficBarrierEntry& GetBarrier(const ILibrary& library, const std::_tstring& name)
   {
      const auto* pEntry = library.GetTrafficBarrierEntry(name.c_str());
      if (pEntry == nullptr) PGS_THROW_UNWIND(ModelHasErrors, _T("The barrier \"") + name + _T("\" isn't in the library. Select another barrier."));
      return *pEntry;
   }
}

std::shared_ptr<const Native::RailingSystem> CBridgeModelBuilder::CreateRailingSystem(const CRailingSystem& input, pgsTypes::TrafficBarrierOrientation side) const
{
   GET_IFACE2(m_pBroker, ILibrary, pLibrary);
   const auto exterior = CreateBarrier(GetBarrier(*pLibrary, input.strExteriorRailing), side);
   std::optional<Native::RailingSystem::Sidewalk> sidewalk;
   std::optional<Native::Barrier> interior;
   if (input.bUseSidewalk)
   {
      using Placement = Native::RailingSystem::SidewalkPlacement;
      sidewalk = { input.LeftDepth, input.RightDepth, input.Width, input.bBarriersOnTopOfSidewalk ? Placement::BeneathBarriers : Placement::BetweenBarriers, input.bSidewalkStructurallyContinuous };
      if (input.bUseInteriorRailing) interior.emplace(CreateBarrier(GetBarrier(*pLibrary, input.strInteriorRailing), side));
   }
   return std::make_shared<Native::RailingSystem>(GetBridgeSide(side), exterior, sidewalk, interior);
}

Native::Barrier CBridgeModelBuilder::CreateBarrier(const TrafficBarrierEntry& entry, pgsTypes::TrafficBarrierOrientation side) const
{
   CComPtr<IPolyShape> polyShape;
   entry.CreatePolyShape(side, &polyShape);
   const auto shape = geomUtil::GetNativeShape(CComQIPtr<IShape>(polyShape));

   // the toes are the corners of the bottom of the barrier, which is a very thin slice at Y = 0
   const auto box = shape->GetBoundingBox();
   const auto bottom = shape->CreateClippedShape(WBFL::Geometry::Rect2d(-1.0e6, 0.0, 1.0e6, 1.0e-4));
   const auto toes = bottom ? bottom->GetBoundingBox() : WBFL::Geometry::Rect2d(0, 0, 0, 0);
   const Float64 leftToe = toes.Left() - box.Left();
   const Float64 rightToe = box.Right() - toes.Right();
   const bool isLeft = side == pgsTypes::tboLeft;
   const Native::Barrier::Edges edges{ entry.GetCurbOffset(), isLeft ? rightToe : leftToe, isLeft ? leftToe : rightToe };

   const auto installIntervalIdx = m_Intervals.GetInstallRailingSystemInterval();
   auto material = std::make_shared<CCalculatedMaterial>(
      [=, materials = m_pMaterials](IntervalIndexType intervalIdx) { return installIntervalIdx < intervalIdx ? materials.lock()->GetRailingSystemEc(side, intervalIdx) : 0.0; },
      [=, materials = m_pMaterials](IntervalIndexType intervalIdx) { return installIntervalIdx < intervalIdx ? materials.lock()->GetRailingSystemWeightDensity(side, intervalIdx) : 0.0; });
   return Native::Barrier(*shape, edges, material, entry.IsBarrierStructurallyContinuous());
}

std::shared_ptr<const Native::HaunchDepthFunction> CBridgeModelBuilder::CreateHaunchDepthFunctionFromSpans(const CPrecastSegmentData& segment) const
{
   GET_IFACE2(m_pBroker, IBridge, pBridge);
   GET_IFACE2(m_pBroker, IPointOfInterest, pPoi);
   const auto& segmentKey = segment.GetSegmentKey();
   const Float64 startOfSegment = pPoi->ConvertSegmentCoordinateToGirderlineCoordinate(segmentKey, 0.0);

   std::shared_ptr<Native::CompositeHaunchDepthFunction> haunch;
   const SpanIndexType endSpanIdx = segment.GetSpan(pgsTypes::metEnd)->GetIndex();
   for (SpanIndexType spanIdx = segment.GetSpan(pgsTypes::metStart)->GetIndex(); spanIdx <= endSpanIdx; spanIdx++)
   {
      const CSpanKey spanKey(spanIdx, segmentKey.girderIndex);
      const Float64 length = pBridge->GetSpanLength(spanKey); // from pier to pier
      const auto depths = m_BridgeDesc.GetSpan(spanIdx)->GetDirectHaunchDepths(segmentKey.girderIndex);
      if (haunch)
      {
         haunch->AddLayout(length, depths);
         continue;
      }
      const Float64 startOfSpan = pPoi->ConvertPoiToGirderlineCoordinate(pPoi->ConvertSpanPointToPoi(spanKey, 0.0));
      haunch = std::make_shared<Native::CompositeHaunchDepthFunction>(startOfSpan - startOfSegment, length, depths);
   }
   return haunch;
}
