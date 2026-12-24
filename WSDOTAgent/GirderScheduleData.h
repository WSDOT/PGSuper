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

#include <PGSuperTypes.h>
#include <PsgLib\Keys.h>
#include <Materials/Rebar.h>
#include "DebondResults.h"

#include <array>
#include <map>
#include <memory>
#include <optional>
#include <vector>

class CGirderScheduleDimensions;
namespace WBFL { namespace EAF { class Broker; } }

/// The values of the WSDOT girder schedule for one girder, in system units and not rounded.
///
/// The girder schedule report and its export to Excel must always agree, so both get their values from this class.
/// Values that don't apply to a girder are empty.
struct CGirderScheduleData
{
   /// Schedules are for girders that have only one segment. The class IDs of the beam families are in Plugins\BeamFamilyCLSID.h.
   static CGirderScheduleData Create(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CGirderKey& girderKey, const CLSID& familyCLSID, const CGirderScheduleDimensions& dimensions);

   CGirderKey girderKey;
   std::_tstring girderSeries;            ///< not for slabs
   std::optional<Float64> Hg;             ///< depth, slabs only
   std::optional<Float64> topWidth;       ///< slabs and deck bulb tees
   Float64 planLength = 0;

   // voids, slabs only. Solid slabs have 0 voids.
   Float64 nVoids = 0;
   Float64 extVoidDiameter = 0;
   Float64 intVoidDiameter = 0;

   std::array<Float64, 2> skewAngle{ 0, 0 };        ///< theta 1 and 2
   std::array<std::optional<Float64>, 2> bearingDistance; ///< P1 and P2. Not for slabs, and not at a continuous or integral pier

   Float64 fc = 0;                        ///< at 28 days
   Float64 fci = 0;                       ///< at release

   // strands
   bool bCanReportPrestressInformation = true; ///< false if the strand input isn't consistent with the standard WSDOT details
   StrandIndexType Ns = 0;                ///< straight strands
   StrandIndexType Nh = 0;                ///< harped strands
   StrandIndexType Nt = 0;                ///< temporary strands
   StrandIndexType nMaxTemporary = 0;     ///< the most temporary strands this type of girder can have
   pgsTypes::TTSUsage temporaryStrandUsage = pgsTypes::ttsPretensioned;
   StrandIndexType nDebonded = 0;         ///< debonded straight strands, not for slabs

   std::optional<Float64> E;              ///< bottom of girder to CG of straight strands at mid-span, if there are straight strands
   std::optional<Float64> Fcl;            ///< bottom of girder to CG of harped strands at the harping point, if there are harped strands
   std::optional<Float64> Fo;             ///< top of girder to CG of harped strands at the start of the girder, if there are harped strands

   std::array<ConfigStrandFillVector, 2> extendedStrands; ///< straight strands that are extended at each end

   int debondResult = DEBOND_ERROR_NONE;
   std::vector<CDebondResults::DebondInformation> debondInfo; ///< strands for each debonded length

   /// One row of straight strands, slabs only
   struct StrandRow
   {
      StrandIndexType nStrands = 0;
      ConfigStrandFillVector extendedStrands;
      std::map<Float64, ConfigStrandFillVector> debondedStrands; ///< strands for each debonded length
   };
   std::array<StrandRow, 3> strandRows;   ///< extended and debonded strands are only in the first two rows

   // "A" and H1 are the same at both ends if the bridge has one slab offset
   bool bOneSlabOffset = true;
   std::array<std::optional<Float64>, 2> slabOffset;    ///< "A". Not for nonstructural decks
   std::array<std::optional<Float64>, 2> stirrupHeight; ///< H1. Only WF girders and U-beams

   // camber
   std::optional<Float64> screedCamber;   ///< C. Not for nonstructural decks
   Float64 lowerBoundCamber = 0;          ///< at minDays
   Float64 upperBoundCamber = 0;          ///< at maxDays
   Float64 minDays = 0;
   Float64 maxDays = 0;

   // The camber timing of WSDOT BDM 5.2.4.B, "D @ 40 Days" and "D @ 120 Days"
   static constexpr Float64 BDM_MIN_DAYS = 40;
   static constexpr Float64 BDM_MAX_DAYS = 120;

   /// Returns a note if the camber timing of the project criteria isn't the timing of the WSDOT BDM. Empty if it is.
   std::_tstring GetCamberTimingMessage() const;

   enum class SagWarning
   {
      None,
      FinalCamberDownward,                ///< the final camber of a girder with a nonstructural deck is downward
      ScreedCamberGreater,                ///< C is greater than the camber at time of deck casting
      ScreedCamberNearlyEqual             ///< C is nearly equal to it
   };
   SagWarning sagWarning = SagWarning::None;
   std::_tstring sagCamberType;           ///< the camber the project criteria use for the sag check: lower bound, average or upper bound
   bool bMightSagAtLowerBoundCamber = false; ///< C is greater than the lower bound camber, which isn't the camber of the sag check
   Float64 lowerBoundCamberFactor = 0;

   /// One zone of transverse reinforcement
   struct StirrupZone
   {
      WBFL::Materials::Rebar::Size barSize = WBFL::Materials::Rebar::Size::bsNone;
      Float64 spacing = 0;
      Float64 length = 0;
   };
   int stirrupResult = 0;                 ///< the zones are valid if this isn't negative, otherwise it is one of STIRRUP_ERROR_*
   std::array<StirrupZone, 3> stirrupZones;

   /// Returns why there aren't any stirrup zones. Empty if there are.
   std::_tstring GetStirrupMessage() const;

   /// Longitudinal bars of one row, slabs only
   struct LongitudinalBars
   {
      WBFL::Materials::Rebar::Size barSize;
      IndexType nBars;
      bool operator==(const LongitudinalBars&) const = default;
   };
   std::vector<LongitudinalBars> topBars;    ///< G1
   std::vector<LongitudinalBars> bottomBars; ///< G2

   // lifting and shipping. Empty if not analyzed
   std::optional<Float64> liftingLoopLocation;
   std::optional<Float64> shippingDeflection; ///< maximum mid-span deflection, includes precamber
   Float64 precamber = 0;
   std::optional<Float64> leadingOverhang;    ///< L1
   std::optional<Float64> trailingOverhang;   ///< L2
   std::optional<Float64> rollStiffness;      ///< of the haul truck
   std::optional<Float64> wheelSpacing;       ///< of the haul truck
   bool bHasHaulTruck = false;

   bool bIsSlab = false;

   /// Top flange thickness at a tenth point
   struct TopFlangeThickness
   {
      Uint16 tenthPoint;                  ///< 1 and 11 are the centerlines of bearing
      std::vector<Float64> thickness;     ///< of each flange

      bool IsBearing() const { return tenthPoint == 1 || tenthPoint == 11; }
      Float64 GetLocation() const { return (tenthPoint - 1) / 10.; } ///< fraction of the span length
   };

   /// Returns the top flange thickness along a segment. Empty if the top flange isn't thickened.
   static std::vector<TopFlangeThickness> GetTopFlangeThicknesses(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CSegmentKey& segmentKey);
};
