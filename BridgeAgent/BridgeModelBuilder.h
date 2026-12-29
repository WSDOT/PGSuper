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

#pragma once

#include "BridgeGeometryModelBuilder.h"
#include <GenericBridgeModel/GenericBridgeModel.h>
#include <functional>

class CBridgeDescription2;
class CDeckDescription2;
class CIntervalManager;
class CPrecastSegmentData;
class CRailingSystem;
class IMaterials;
class TrafficBarrierEntry;
namespace WBFL::EAF { class Broker; }

/// @brief Builds the bridge model for the analysis from the bridge description
///
/// The stages of the bridge model are the analysis intervals.
class CBridgeModelBuilder
{
public:
   /// @param pBroker the broker
   /// @param bridgeDesc the input. It must exist as long as this object.
   /// @param intervals the analysis intervals. They must exist as long as this object.
   CBridgeModelBuilder(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CBridgeDescription2& bridgeDesc, const CIntervalManager& intervals);

   /// @brief Receives a problem with the input of a girder. An error means that a part of the girder couldn't be modeled as it was input.
   using ReportProblem = std::function<void(const CGirderKey& girderKey, const std::_tstring& message, bool isError)>;
   void SetReportProblem(ReportProblem report);

   /// @brief Creates the bridge with its girders. The deck, the railing systems, the haunches, the prestressing and the reinforcement of the girders aren't there yet.
   /// @param geometry the framing geometry, with the boundary of the deck
   /// @param orientations how much each segment is rotated
   std::unique_ptr<WBFL::GenericBridge::Bridge> CreateBridge(std::shared_ptr<const WBFL::COGO::BridgeFramingGeometry> geometry, const GirderOrientationCollection& orientations) const;

   /// @brief Creates a segment with input that can be a proposed change to the project. It doesn't have its precamber, haunch and orientation.
   std::unique_ptr<WBFL::GenericBridge::GirderSegment> CreateProposedSegment(const CPrecastSegmentData& segment, const WBFL::COGO::BridgeFramingGeometry& geometry) const;

   /// @brief Adds the deck and the railing systems
   ///
   /// The casting regions of the deck depend on the heights of the girders, so the girders must be available from IBridge and IGirder.
   void AddDeck(WBFL::GenericBridge::Bridge& bridge) const;

   /// @brief Creates the haunch along a segment from depths that are given along the spans
   std::shared_ptr<const WBFL::GenericBridge::HaunchDepthFunction> CreateHaunchDepthFunctionFromSpans(const CPrecastSegmentData& segment) const;

private:
   using MaterialPtr = std::shared_ptr<const WBFL::GenericBridge::Material>;

   std::shared_ptr<WBFL::EAF::Broker> m_pBroker;
   std::weak_ptr<IMaterials> m_pMaterials; // the materials are in the bridge model, which is in the object that implements this interface
   const CBridgeDescription2& m_BridgeDesc;
   const CIntervalManager& m_Intervals;
   bool m_IsTimeStepAnalysis;
   ReportProblem m_Report;

   void AddGirder(WBFL::GenericBridge::Bridge& bridge, const CGirderKey& girderKey, const GirderOrientationCollection& orientations) const;
   std::unique_ptr<WBFL::GenericBridge::GirderSegment> CreateSegment(const CPrecastSegmentData& segment, const std::vector<WBFL::GenericBridge::SegmentLayout>& layouts) const;
   MaterialPtr CreateSegmentMaterial(const CSegmentKey& segmentKey, bool isAgeAdjusted) const;
   MaterialPtr CreateLongitudinalJointMaterial() const;
   MaterialPtr CreateClosureMaterial(const CPrecastSegmentData& segment, pgsTypes::MemberEndType end) const;

   void SetSurface(WBFL::GenericBridge::Bridge& bridge) const;
   std::shared_ptr<const WBFL::GenericBridge::BridgeDeck> CreateDeck() const;
   void AddDeckRebar(WBFL::GenericBridge::BridgeDeck& deck) const;
   MaterialPtr CreateDeckMaterial(IndexType regionIdx, bool isAgeAdjusted) const;
   std::vector<WBFL::GenericBridge::CastingRegion> CreateCastingRegions() const;

   std::shared_ptr<const WBFL::GenericBridge::RailingSystem> CreateRailingSystem(const CRailingSystem& railingSystem, pgsTypes::TrafficBarrierOrientation side) const;
   WBFL::GenericBridge::Barrier CreateBarrier(const TrafficBarrierEntry& entry, pgsTypes::TrafficBarrierOrientation side) const;
};
