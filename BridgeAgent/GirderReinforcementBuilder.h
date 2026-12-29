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

#include <GenericBridgeModel/SuperstructureMember.h>
#include <PsgLib/LongitudinalRebarData.h>

class CPrecastSegmentData;
class CSplicedGirderData;

/// @brief Creates the bars and the strand materials of the girders from the bridge description
///
/// The stages of the bridge model are the analysis intervals.
class CGirderReinforcementBuilder
{
public:
   /// @brief When something happens to a segment
   struct Intervals
   {
      IntervalIndexType StressStrands;
      IntervalIndexType Release; ///< of the prestressing
      IntervalIndexType Lifting;
      IntervalIndexType Hauling;
      IntervalIndexType RemoveTemporaryStrands;
      IntervalIndexType CastClosureJoint; ///< after the segment. INVALID_INDEX if there isn't one.
   };

   /// @param girder the input. It must exist as long as this object.
   /// @param member the girder in the bridge model. It must exist as long as this object.
   CGirderReinforcementBuilder(const CSplicedGirderData& girder, const WBFL::GenericBridge::SuperstructureMember& member);

   /// @brief The bars and strand materials of a segment and of the closure joint after it. The strands and tendons aren't there yet.
   WBFL::GenericBridge::SegmentReinforcement CreateReinforcement(SegmentIndexType segIdx, const Intervals& intervals) const;

private:
   const CSplicedGirderData& m_Girder;
   const WBFL::GenericBridge::SuperstructureMember& m_Member;

   static IntervalIndexType GetTemporaryStrandStressingInterval(const CPrecastSegmentData& segment, const Intervals& intervals);
   WBFL::GenericBridge::RebarLayout CreateSegmentRebar(const CPrecastSegmentData& segment, const Intervals& intervals) const;
   WBFL::GenericBridge::RebarLayout CreateClosureJointRebar(const CPrecastSegmentData& segment, const Intervals& intervals) const;
   std::vector<Float64> GetDepthChanges(const CPrecastSegmentData& segment) const;
   WBFL::GenericBridge::RebarRow::Bars CreateBars(const CLongitudinalRebarData& rebar, const CLongitudinalRebarData::RebarRow& row, IntervalIndexType intervalIdx) const;
};
