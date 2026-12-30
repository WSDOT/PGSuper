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

#include "StdAfx.h"
#include "GirderScheduleData.h"
#include "GirderScheduleDimensions.h"
#include "WSDOTReinforcement.h"

#include <IFace/Tools.h>
#include <IFace\AnalysisResults.h>
#include <IFace\Artifact.h>
#include <IFace\Bridge.h>
#include <IFace\GirderHandling.h>
#include <IFace\Intervals.h>
#include <IFace/PointOfInterest.h>
#include <IFace\Project.h>

#include <PgsExt\GirderArtifact.h>
#include <PsgLib\BridgeDescription2.h>
#include <PsgLib\PointOfInterest.h>
#include <psgLib/CreepCriteria.h>
#include <psgLib/GirderLibraryEntry.h>
#include <psgLib/LimitsCriteria.h>
#include <psgLib\SpecLibraryEntry.h>
#include <Plugins\BeamFamilyCLSID.h>
#include <System\Checks.h>
#include <optional>

#include <algorithm>
#include <sstream>

namespace
{
   constexpr std::array<pgsTypes::MemberEndType, 2> ENDS{ pgsTypes::metStart, pgsTypes::metEnd };

   // Everything the collection functions need to know about the segment
   struct Segment
   {
      std::shared_ptr<WBFL::EAF::Broker> pBroker;
      const CBridgeDescription2* pBridgeDesc;
      const CSplicedGirderData* pGirder;
      const CPrecastSegmentData* pSegment;
      CSegmentKey segmentKey;
      CLSID familyCLSID;
      IntervalIndexType releaseIntervalIdx;
      IntervalIndexType finalIntervalIdx;
      pgsPointOfInterest poiStart;
      pgsPointOfInterest poiMidSpan;
      std::optional<pgsPointOfInterest> poiHarp; // the first harping point. Girders that can't have harped strands don't have one

      bool IsSlab() const { return familyCLSID == CLSID_SlabBeamFamily; }
   };

   Segment GetSegment(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CGirderKey& girderKey, const CLSID& familyCLSID)
   {
      Segment segment;
      segment.pBroker = pBroker;
      segment.familyCLSID = familyCLSID;

      GET_IFACE2(pBroker, IBridgeDescription, pIBridgeDesc);
      segment.pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
      segment.pGirder = segment.pBridgeDesc->GetGirderGroup(girderKey.groupIndex)->GetGirder(girderKey.girderIndex);
      segment.pSegment = segment.pGirder->GetSegment(0);
      segment.segmentKey = segment.pSegment->GetSegmentKey();

      GET_IFACE2(pBroker, IIntervals, pIntervals);
      segment.releaseIntervalIdx = pIntervals->GetPrestressReleaseInterval(segment.segmentKey);
      segment.finalIntervalIdx = pIntervals->GetIntervalCount() - 1;

      GET_IFACE2(pBroker, IPointOfInterest, pPoi);
      PoiList midSpan;
      pPoi->GetPointsOfInterest(segment.segmentKey, POI_5L | POI_ERECTED_SEGMENT, &midSpan);
      ATLASSERT(midSpan.size() == 1);

      PoiList harpingPoints;
      pPoi->GetPointsOfInterest(segment.segmentKey, POI_HARPINGPOINT, &harpingPoints);
      ATLASSERT(harpingPoints.size() <= 2);

      segment.poiStart = pgsPointOfInterest(segment.segmentKey, 0.0);
      segment.poiMidSpan = midSpan.front().get();
      if (!harpingPoints.empty()) segment.poiHarp = harpingPoints.front().get();
      return segment;
   }

   Float64 GetLibraryDimension(const GirderLibraryEntry* pEntry, LPCTSTR name)
   {
      for (const auto& [dimension, value] : pEntry->GetDimensions())
      {
         if (dimension == name) return value;
      }
      return 0; // solid slabs don't have dimensions of voids
   }

   void GetGeometry(const Segment& segment, CGirderScheduleData& data)
   {
      GET_IFACE2(segment.pBroker, ISectionProperties, pSectProp);
      GET_IFACE2(segment.pBroker, IGirder, pGirder);
      GET_IFACE2(segment.pBroker, IBridge, pBridge);

      const Float64 Hg = pSectProp->GetHg(segment.releaseIntervalIdx, segment.poiMidSpan);
      if (segment.IsSlab())
      {
         data.Hg = Hg;

         const auto* pEntry = segment.pGirder->GetGirderLibraryEntry();
         data.nVoids = GetLibraryDimension(pEntry, _T("Number_of_Voids"));
         data.extVoidDiameter = GetLibraryDimension(pEntry, _T("D1"));
         data.intVoidDiameter = GetLibraryDimension(pEntry, _T("D2"));
      }
      else
      {
         data.girderSeries = segment.pGirder->GetGirderName();
      }

      if (segment.IsSlab() || segment.familyCLSID == CLSID_DeckBulbTeeBeamFamily)
      {
         data.topWidth = pGirder->GetTopWidth(segment.poiMidSpan);
      }

      data.planLength = pBridge->GetSegmentPlanLength(segment.segmentKey);

      for (auto end : ENDS)
      {
         auto angle = pBridge->GetSegmentSkewAngle(segment.segmentKey, end);
         data.skewAngle[end] = angle.GetValue();

         if (segment.IsSlab())
            continue;

         const PierIndexType pierIdx = segment.segmentKey.groupIndex + (end == pgsTypes::metStart ? 0 : 1);
         bool bContinuousLeft, bContinuousRight, bIntegralLeft, bIntegralRight;
         pBridge->IsContinuousAtPier(pierIdx, &bContinuousLeft, &bContinuousRight);
         pBridge->IsIntegralAtPier(pierIdx, &bIntegralLeft, &bIntegralRight);
         if (end == pgsTypes::metStart ? (bContinuousLeft || bIntegralLeft) : (bContinuousRight || bIntegralRight))
            continue;

         // the end distance is a plan view dimension that needs to
         // be adjusted for the installed girder slope and the height of the girder
         const Float64 slope = pBridge->GetSegmentSlope(segment.segmentKey);
         const Float64 D = (end == pgsTypes::metStart ? pBridge->GetSegmentStartEndDistance(segment.segmentKey) : pBridge->GetSegmentEndEndDistance(segment.segmentKey));
         data.bearingDistance[end] = D * sqrt(1 + slope * slope) + (end == pgsTypes::metStart ? -1 : 1) * slope * Hg;
      }

      GET_IFACE2(segment.pBroker, IMaterials, pMaterial);
      data.fc = pMaterial->GetSegmentDesignFc(segment.segmentKey, segment.finalIntervalIdx);
      data.fci = pMaterial->GetSegmentDesignFc(segment.segmentKey, segment.releaseIntervalIdx);
   }

   void GetStrandRows(const Segment& segment, CGirderScheduleData& data)
   {
      GET_IFACE2(segment.pBroker, IStrandGeometry, pStrandGeometry);
      for (RowIndexType rowIdx = 0; rowIdx < data.strandRows.size(); rowIdx++)
      {
         auto& row = data.strandRows[rowIdx];
         row.nStrands = pStrandGeometry->GetNumStrandInRow(segment.poiStart, rowIdx, pgsTypes::Straight);
         if (1 < rowIdx || row.nStrands == 0)
            continue; // GetStrandsInRow can't be called for a row that doesn't exist

         for (auto strandIdx : pStrandGeometry->GetStrandsInRow(segment.poiStart, rowIdx, pgsTypes::Straight))
         {
            if (pStrandGeometry->IsExtendedStrand(segment.poiStart, strandIdx, pgsTypes::Straight))
            {
               row.extendedStrands.push_back(strandIdx);
            }

            if (pStrandGeometry->IsStrandDebonded(segment.poiStart, strandIdx, pgsTypes::Straight))
            {
               for (const auto& info : data.debondInfo)
               {
                  if (std::find(info.Strands.begin(), info.Strands.end(), strandIdx) != info.Strands.end())
                  {
                     row.debondedStrands[info.Length].push_back(strandIdx);
                  }
               }
            }
         }
      }
   }

   void GetStrands(const Segment& segment, CGirderScheduleData& data)
   {
      GET_IFACE2(segment.pBroker, IStrandGeometry, pStrandGeometry);
      const auto& segmentKey = segment.segmentKey;

      // WSDOT schedules don't support the straight-web strand option (except for slab beams)
      data.bCanReportPrestressInformation =
         !(pStrandGeometry->GetAreHarpedStrandsForcedStraight(segmentKey) && !segment.IsSlab()) &&
         segment.pSegment->Strands.GetStrandDefinitionType() != pgsTypes::sdtDirectSelection;

      data.Ns = pStrandGeometry->GetStrandCount(segmentKey, pgsTypes::Straight);
      data.Nh = pStrandGeometry->GetStrandCount(segmentKey, pgsTypes::Harped);
      data.debondResult = CDebondResults().GetDebondDetails(segment.pBroker, segmentKey, data.debondInfo);

      if (data.bCanReportPrestressInformation)
      {
         data.Nt = pStrandGeometry->GetStrandCount(segmentKey, pgsTypes::Temporary);
         data.nMaxTemporary = pStrandGeometry->GetMaxStrands(segmentKey, pgsTypes::Temporary);
         data.temporaryStrandUsage = segment.pSegment->Strands.GetTemporaryStrandUsage();

         if (segment.IsSlab())
            GetStrandRows(segment, data);
         else
            data.nDebonded = pStrandGeometry->GetNumDebondedStrands(segmentKey, pgsTypes::Straight, pgsTypes::dbetEither);
      }

      for (auto end : ENDS)
      {
         for (StrandIndexType strandIdx = 0; strandIdx < data.Ns; strandIdx++)
         {
            if (pStrandGeometry->IsExtendedStrand(segmentKey, end, strandIdx, pgsTypes::Straight))
            {
               data.extendedStrands[end].push_back(strandIdx);
            }
         }
      }

      GET_IFACE2(segment.pBroker, ISectionProperties, pSectProp);
      auto eccentricity = [&](const pgsPointOfInterest& poi, pgsTypes::StrandType strandType)
         {
            return pStrandGeometry->GetEccentricity(segment.releaseIntervalIdx, poi, strandType).Y();
         };

      if (0 < data.Ns)
      {
         data.E = pSectProp->GetY(segment.releaseIntervalIdx, segment.poiMidSpan, pgsTypes::BottomGirder) - eccentricity(segment.poiMidSpan, pgsTypes::Straight);
      }

      if (0 < data.Nh)
      {
         // measure Fcl at the harp point - when there is precamber, the harp strand eccentricity varies
         // between the harp points. The input for harped strand eccentricty and the Fcl on the WSDOT
         // drawings is at the harp point
         //
         // Harped strands always have a harping point (WSDOT, 2026-12-30). Another location must not be used instead, it would give a wrong Fcl.
         // Fcl and Fo are N/A if there aren't any harped strands.
         PRECONDITIONX(segment.poiHarp.has_value(), _T("The girder has harped strands, but no harping point"));
         data.Fcl = pSectProp->GetY(segment.releaseIntervalIdx, *segment.poiHarp, pgsTypes::BottomGirder) - eccentricity(*segment.poiHarp, pgsTypes::Harped);
         data.Fo = pSectProp->GetY(segment.releaseIntervalIdx, segment.poiStart, pgsTypes::TopGirder) + eccentricity(segment.poiStart, pgsTypes::Harped);
      }
   }

   void GetSlabOffsets(const Segment& segment, const CGirderScheduleDimensions& dimensions, CGirderScheduleData& data)
   {
      data.bOneSlabOffset = (segment.pBridgeDesc->GetSlabOffsetType() == pgsTypes::sotBridge);
      const bool bDeck = !IsNonstructuralDeck(segment.pBridgeDesc->GetDeckDescription()->GetDeckType());
      const bool bStirrupHeight = (segment.familyCLSID == CLSID_WFBeamFamily || segment.familyCLSID == CLSID_UBeamFamily);

      GET_IFACE2(segment.pBroker, IBridge, pBridge);
      GET_IFACE2(segment.pBroker, ISectionProperties, pSectProp);
      for (auto end : ENDS)
      {
         const Float64 slabOffset = data.bOneSlabOffset ? segment.pBridgeDesc->GetSlabOffset() : segment.pSegment->GetSlabOffset(end);
         if (bDeck)
         {
            data.slabOffset[end] = slabOffset;
         }

         if (bStirrupHeight)
         {
            // H1 (Hg + "A" + 3")
            pgsPointOfInterest poi(segment.poiStart);
            if (end == pgsTypes::metEnd && !data.bOneSlabOffset)
            {
               poi.SetDistFromStart(pBridge->GetSegmentLength(segment.segmentKey));
            }
            data.stirrupHeight[end] = dimensions.GetStirrupHeight(pSectProp->GetHg(segment.releaseIntervalIdx, poi), slabOffset);
         }
      }
   }

   void GetCamber(const Segment& segment, CGirderScheduleData& data)
   {
      GET_IFACE2(segment.pBroker, ILibrary, pLib);
      GET_IFACE2(segment.pBroker, ISpecification, pSpec);
      const auto* pSpecEntry = pLib->GetSpecEntry(pSpec->GetSpecification().c_str());
      const auto& creep_criteria = pSpecEntry->GetCreepCriteria();
      const auto& limits_criteria = pSpecEntry->GetLimitsCriteria();
      data.minDays = WBFL::Units::ConvertFromSysUnits(creep_criteria.CreepDuration2Min, WBFL::Units::Measure::Day);
      data.maxDays = WBFL::Units::ConvertFromSysUnits(creep_criteria.CreepDuration2Max, WBFL::Units::Measure::Day);

      GET_IFACE2(segment.pBroker, ICamber, pCamber);
      Float64 upperBound, average, lowerBound;
      pCamber->GetDCamberForGirderScheduleEx(segment.poiMidSpan, pgsTypes::CreepTime::Max, &upperBound, &average, &lowerBound);
      data.upperBoundCamber = upperBound;
      pCamber->GetDCamberForGirderScheduleEx(segment.poiMidSpan, pgsTypes::CreepTime::Min, &upperBound, &average, &lowerBound);
      data.lowerBoundCamber = lowerBound;

      if (IsNonstructuralDeck(segment.pBridgeDesc->GetDeckDescription()->GetDeckType()))
      {
         if (limits_criteria.bCheckSag && pCamber->GetExcessCamber(segment.poiMidSpan, pgsTypes::CreepTime::Max) < 0)
         {
            data.sagWarning = CGirderScheduleData::SagWarning::FinalCamberDownward;
         }
         return;
      }

      const Float64 C = pCamber->GetScreedCamber(segment.poiMidSpan, pgsTypes::CreepTime::Max);
      data.screedCamber = C;
      if (!limits_criteria.bCheckSag)
         return;

      Float64 D = 0;
      switch (limits_criteria.SagCamber)
      {
      case pgsTypes::SagCamber::LowerBoundCamber:
         D = lowerBound;
         data.sagCamberType = _T("lower bound");
         break;
      case pgsTypes::SagCamber::AverageCamber:
         D = average;
         data.sagCamberType = _T("average");
         break;
      case pgsTypes::SagCamber::UpperBoundCamber:
         D = upperBound;
         data.sagCamberType = _T("upper bound");
         break;
      }

      if (D < C)
      {
         data.sagWarning = CGirderScheduleData::SagWarning::ScreedCamberGreater;
      }
      else if (IsEqual(C, D, WBFL::Units::ConvertToSysUnits(0.25, WBFL::Units::Measure::Inch)))
      {
         data.sagWarning = CGirderScheduleData::SagWarning::ScreedCamberNearlyEqual;
      }

      data.bMightSagAtLowerBoundCamber = (lowerBound < C && limits_criteria.SagCamber != pgsTypes::SagCamber::LowerBoundCamber);
      data.lowerBoundCamberFactor = pCamber->GetLowerBoundCamberVariabilityFactor();
   }

   void GetReinforcement(const Segment& segment, CGirderScheduleData& data)
   {
      auto& [zone1, zone2, zone3] = data.stirrupZones;
      CLSID familyCLSID = segment.familyCLSID;
      data.stirrupResult = CWSDOTReinforcement().GetWSDOTReinforcementDetails(segment.pBroker, segment.segmentKey, familyCLSID,
         &zone1.barSize, &zone1.spacing, &zone1.length,
         &zone2.barSize, &zone2.spacing, &zone2.length,
         &zone3.barSize, &zone3.spacing, &zone3.length);
      if (data.stirrupResult < 0)
      {
         data.stirrupZones = {}; // some values might be set
      }

      if (segment.IsSlab())
      {
         GET_IFACE2(segment.pBroker, ILongitudinalRebar, pLongRebar);
         for (const auto& row : pLongRebar->GetSegmentLongitudinalRebarData(segment.segmentKey)->RebarRows)
         {
            auto& bars = (row.Face == pgsTypes::TopFace ? data.topBars : data.bottomBars);
            bars.push_back({ row.BarSize, (IndexType)row.NumberOfBars });
         }
      }
   }

   void GetHandling(const Segment& segment, CGirderScheduleData& data)
   {
      GET_IFACE2(segment.pBroker, IArtifact, pIArtifact);
      const auto* pArtifact = pIArtifact->GetSegmentArtifact(segment.segmentKey);
      const auto* pTruck = segment.pSegment->HandlingData.pHaulTruckLibraryEntry;
      data.bHasHaulTruck = (pTruck != nullptr);

      if (pArtifact->GetLiftingCheckArtifact())
      {
         GET_IFACE2(segment.pBroker, ISegmentLifting, pSegmentLifting);
         data.liftingLoopLocation = pSegmentLifting->GetLeftLiftingLoopLocation(segment.segmentKey);
      }

      if (pArtifact->GetHaulingAnalysisArtifact())
      {
         GET_IFACE2(segment.pBroker, IGirder, pGirder);
         data.precamber = pGirder->GetPrecamber(segment.segmentKey);
         data.shippingDeflection = pGirder->GetSegmentHaulingStabilityProblem(segment.segmentKey)->GetCamber() + data.precamber;

         GET_IFACE2(segment.pBroker, ISegmentHauling, pSegmentHauling);
         data.leadingOverhang = pSegmentHauling->GetLeadingOverhang(segment.segmentKey);
         data.trailingOverhang = pSegmentHauling->GetTrailingOverhang(segment.segmentKey);
         if (pTruck)
         {
            data.rollStiffness = pTruck->GetRollStiffness();
            data.wheelSpacing = pTruck->GetAxleWidth();
         }
      }
   }
}

CGirderScheduleData CGirderScheduleData::Create(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CGirderKey& girderKey, const CLSID& familyCLSID, const CGirderScheduleDimensions& dimensions)
{
   const auto segment = GetSegment(pBroker, girderKey, familyCLSID);

   CGirderScheduleData data;
   data.girderKey = girderKey;
   data.bIsSlab = segment.IsSlab();
   GetGeometry(segment, data);
   GetStrands(segment, data);
   GetSlabOffsets(segment, dimensions, data);
   GetCamber(segment, data);
   GetReinforcement(segment, data);
   GetHandling(segment, data);
   return data;
}

std::_tstring CGirderScheduleData::GetCamberTimingMessage() const
{
   if (IsEqual(minDays, BDM_MIN_DAYS) && IsEqual(maxDays, BDM_MAX_DAYS))
      return _T("");

   std::_tostringstream os;
   os << _T("The camber timing in the project criteria is ") << minDays << _T(" and ") << maxDays << _T(" days. WSDOT BDM 5.2.4.B establishes ")
      << BDM_MIN_DAYS << _T(" and ") << BDM_MAX_DAYS << _T(" days for the lower and upper bound cambers, D.");
   return os.str();
}

std::_tstring CGirderScheduleData::GetStirrupMessage() const
{
   if (0 <= stirrupResult)
      return _T("");

   const std::_tstring message(_T("Reinforcement details could not be listed"));
   switch (stirrupResult)
   {
   case STIRRUP_ERROR_ZONES:
      return message + _T(" because the number of transverse reinforcement zones is not consistent with the girder schedule.");
   case STIRRUP_ERROR_SYMMETRIC:
      return message + _T(" because the girder schedule is for symmetric transverse reinforcement layouts.");
   case STIRRUP_ERROR_STARTZONE:
      return message + _T(" because first zone of transverse reinforcement is not consistent with standard WSDOT details.");
   case STIRRUP_ERROR_LASTZONE:
      return message + (bIsSlab ?
         _T(" because spacing in the last zone is not equal to the smaller of H-3\" or 1'-6\" per the standard WSDOT details.") :
         _T(" because spacing in the last zone is not 1'-6\" per the standard WSDOT details."));
   case STIRRUP_ERROR_BARSIZE:
      return message + _T(" because the bar size is not #5 in one or more zones.");
   case STIRRUP_ERROR_V6:
      return message + _T(" because two different values are needed for V6.");
   default:
      return message + _T(".");
   }
}

std::vector<CGirderScheduleData::TopFlangeThickness> CGirderScheduleData::GetTopFlangeThicknesses(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CSegmentKey& segmentKey)
{
   std::vector<TopFlangeThickness> thicknesses;

   GET_IFACE2(pBroker, IGirder, pGirder);
   if (!pGirder->CanTopFlangeBeLongitudinallyThickened(segmentKey) || IsZero(pGirder->GetTopFlangeThickening(segmentKey)))
      return thicknesses;

   // The table currently in the WSDOT girder standard drawing 5.6-A6-10 lists top flange thickness at 10th points
   // with the first and last point being at the CL Bearing. This implies an erected segment. However, this is girder
   // fabrication data so it makes more sence to list based on 10th points of the actual segment. For this reason,
   // the reference_type variable is introduced. The reporting can be easily changed by changing this variable.
   const PoiAttributeType reference_type = POI_ERECTED_SEGMENT; // POI_RELEASED_SEGMENT;

   GET_IFACE2(pBroker, IPointOfInterest, pPoi);
   PoiList vPoi;
   pPoi->GetPointsOfInterest(segmentKey, POI_TENTH_POINTS | reference_type, &vPoi);

   const FlangeIndexType nFlanges = pGirder->GetTopFlangeCount(segmentKey);
   for (const pgsPointOfInterest& poi : vPoi)
   {
      TopFlangeThickness& tf = thicknesses.emplace_back();
      tf.tenthPoint = poi.IsTenthPoint(reference_type);
      CHECK(tf.tenthPoint != 0); // expecting only 10th Points
      for (FlangeIndexType i = 0; i < nFlanges; i++)
      {
         tf.thickness.push_back(pGirder->GetTopFlangeThickness(poi, i));
      }
   }
   return thicknesses;
}
