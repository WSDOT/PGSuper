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

#pragma Reminder("UPDATE: barrier distribution should be by span")
// On the 2.x branch, RDP originally wrote this code to compute the load
// by span. RAB changed it to be by segment simply because it was easier.
// The thing that made it difficult was in BuildGeometryModel() when building
// the construction line. The segment end points are easy to get. However,
// to build the construction line for spliced girders, the segment/pier
// intersection points are needed. There is also the issue of curved
// bridges where there is an angle point between segments in a girder.
// Using a construction line that goes from pier to pier won't capture
// the angle point and will violate the original layout rules (N nearest)

#include "StdAfx.h"
#include "AnalysisAgent.h"
#include <PsgLib/PGSExceptions.h>
#include <PsgLib/GirderLabel.h>
#include <IFace\Project.h>
#include <IFace\Bridge.h>
#include "BarrierSidewalkLoadDistributionTool.h"
#include <PsgLib\PrecastSegmentData.h>
#include <PsgLib\PierData2.h>
#include <PsgLib\TemporarySupportData.h>

#include <algorithm>

#pragma Reminder("Rewrite pgsBarrierSidewalkLoadDistributionTool so it does not depend on interfaces internally")
// 1. create an input data structure and fill it up with all the data it gets from the agent interfaces
// 2. with dependency on interfaces, this object will be testable with Unit Test tools in isolation of the rest of the system

// utility struct used to store distances between sw/b's and girders
struct SwBDist
{
   GirderIndexType m_Gdr;
   Float64         m_Distance;

   SwBDist(GirderIndexType gdr, Float64 distance):
   m_Gdr(gdr), m_Distance(distance)
   {;}
};

// function class to sort distances
struct SwBDistComparer
{
   pgsTypes::TrafficBarrierOrientation m_Orientation;

   bool operator() (SwBDist i,SwBDist j)
   { 
      if (IsEqual(i.m_Distance, j.m_Distance))
      {
         // Exterior-most girder wins
         if (m_Orientation==pgsTypes::tboLeft)
         {
            return i.m_Gdr > j.m_Gdr;
         }
         else
         {
           return i.m_Gdr < j.m_Gdr;
         }
      }
      else
      {
          return (i.m_Distance < j.m_Distance);
      }
  }

  SwBDistComparer(pgsTypes::TrafficBarrierOrientation orientation):
  m_Orientation(orientation)
  {;}
};

pgsBarrierSidewalkLoadDistributionTool::pgsBarrierSidewalkLoadDistributionTool(std::weak_ptr<IBridgeDescription> pIBridgeDesc, std::weak_ptr<IBridge> pBridge, std::weak_ptr<IGirder> pGirder, std::weak_ptr<IBarriers> pBarriers):
m_pIBridgeDesc(pIBridgeDesc),
m_pIBridge(pBridge),
m_pIGirder(pGirder),
m_pIBarriers(pBarriers),
m_GroupIdx(INVALID_INDEX),
m_SegmentIdx(INVALID_INDEX),
m_DidCompute(false)
{
}

void pgsBarrierSidewalkLoadDistributionTool::Initialize(GroupIndexType grpIdx, SegmentIndexType segIdx,pgsTypes::TrafficBarrierDistribution distType, GirderIndexType nMaxDistributed)
{
   m_GroupIdx = grpIdx;
   m_SegmentIdx = segIdx;
   m_DistType = distType;
   m_nMaxDistributed = nMaxDistributed;

   m_SegmentLoadFractionData.Init();
   m_DidCompute = false;
}

void pgsBarrierSidewalkLoadDistributionTool::GetTrafficBarrierLoadFraction(GirderIndexType gdrIdx,
                                                                           Float64* pFraExtLeft, Float64* pFraIntLeft,
                                                                           Float64* pFraExtRight,Float64* pFraIntRight)
{
   if (!m_DidCompute)
   {
      // Fill m_SegmentLoadFractionData
      Compute();

      m_DidCompute = true;
   }

   if (0 <= gdrIdx && gdrIdx < m_SegmentLoadFractionData.m_GirderLoadFractions.size())
   {
      const GlfData& rglf = m_SegmentLoadFractionData.m_GirderLoadFractions[gdrIdx];

      *pFraExtLeft  = rglf.GMSWs[LeftExteriorBarrier]  == 0 ? 0 : (Float64)rglf.GMSWs[LeftExteriorBarrier]  / m_SegmentLoadFractionData.m_GMSWsAppliedTo[LeftExteriorBarrier];
      *pFraIntLeft  = rglf.GMSWs[LeftInteriorBarrier]  == 0 ? 0 : (Float64)rglf.GMSWs[LeftInteriorBarrier]  / m_SegmentLoadFractionData.m_GMSWsAppliedTo[LeftInteriorBarrier];
      *pFraExtRight = rglf.GMSWs[RightExteriorBarrier] == 0 ? 0 : (Float64)rglf.GMSWs[RightExteriorBarrier] / m_SegmentLoadFractionData.m_GMSWsAppliedTo[RightExteriorBarrier];
      *pFraIntRight = rglf.GMSWs[RightInteriorBarrier] == 0 ? 0 : (Float64)rglf.GMSWs[RightInteriorBarrier] / m_SegmentLoadFractionData.m_GMSWsAppliedTo[RightInteriorBarrier];
   }
   else
   {
      ATLASSERT(false); // girder is out of range, this should never happen.
      *pFraExtLeft  = 0.0;
      *pFraIntLeft  = 0.0;
      *pFraExtRight = 0.0;
      *pFraIntRight = 0.0;
   }
}

void pgsBarrierSidewalkLoadDistributionTool::GetSidewalkLoadFraction(GirderIndexType gdrIdx, Float64* pFraSwLeft, Float64* pFraSwRight)
{
   if (!m_DidCompute)
   {
      // Fill m_SegmentLoadFractionData
      Compute();

      m_DidCompute = true;
   }

   if (0 <= gdrIdx && gdrIdx < m_SegmentLoadFractionData.m_GirderLoadFractions.size())
   {
      const GlfData& rglf = m_SegmentLoadFractionData.m_GirderLoadFractions[gdrIdx];

      *pFraSwLeft  = rglf.GMSWs[LeftSidewalk]  == 0 ? 0 : (Float64)rglf.GMSWs[LeftSidewalk]  / m_SegmentLoadFractionData.m_GMSWsAppliedTo[LeftSidewalk];
      *pFraSwRight = rglf.GMSWs[RightSidewalk] == 0 ? 0 : (Float64)rglf.GMSWs[RightSidewalk] / m_SegmentLoadFractionData.m_GMSWsAppliedTo[RightSidewalk];
   }
   else
   {
      ATLASSERT(false); // girder is out of range, this should never happen.
      *pFraSwLeft  = 0.0;
      *pFraSwRight = 0.0;
   }
}


void pgsBarrierSidewalkLoadDistributionTool::Compute()
{
   ATLASSERT(m_GroupIdx != INVALID_INDEX); // failed to call Initialize?

   // First build geometry model
   BuildGeometryModel();

   auto bridge = m_pIBridge.lock();
   auto barriers = m_pIBarriers.lock();

   // Fill GlfData with zeros
   GirderIndexType nGirders = bridge->GetGirderCount(m_GroupIdx);
   m_SegmentLoadFractionData.m_GirderLoadFractions.assign(nGirders, GlfData());

   // Get total GMSWs From geometry model
   m_SegmentLoadFractionData.m_TotalGMSWs = m_GMSWInterSectionPoints.size();

   // Some needed logicals
   bool hasLeftSw   = barriers->HasSidewalk(pgsTypes::tboLeft);
   bool hasRightSw  = barriers->HasSidewalk(pgsTypes::tboRight);
   bool hasLeftInt  = barriers->HasInteriorBarrier(pgsTypes::tboLeft);
   bool hasRightInt = barriers->HasInteriorBarrier(pgsTypes::tboRight);

   // Compute load fractions for each barrier element
   // Left exterior barrier
   Float64 weight = barriers->GetExteriorBarrierWeight(pgsTypes::tboLeft);
   if (0.0 < weight)
   {
      Float64 cgOffset = barriers->GetExteriorBarrierCgToDeckEdge(pgsTypes::tboLeft);

      ComputeBarrierLoadDistribution(pgsTypes::tboLeft, cgOffset, LeftExteriorBarrier, true);
   }

   // Left Sidewalk
   if(hasLeftSw)
   {
      // centerline sidewalk is between dead load edges
      Float64 intEdge, extEdge;
      barriers->GetSidewalkDeadLoadEdges(pgsTypes::tboLeft, &intEdge, &extEdge);

      ComputeSidewalkLoadDistribution(pgsTypes::tboLeft, extEdge, intEdge, LeftSidewalk, hasRightSw);
   }

   // Left interior barrier
   if (hasLeftInt)
   {
      Float64 cgOffset = barriers->GetInteriorBarrierCgToDeckEdge(pgsTypes::tboLeft);

      ComputeBarrierLoadDistribution(pgsTypes::tboLeft, cgOffset, LeftInteriorBarrier, hasRightInt);
   }

   // Right exterior barrier
   weight = barriers->GetExteriorBarrierWeight(pgsTypes::tboRight);
   if (0.0 < weight)
   {
      Float64 cgOffset = barriers->GetExteriorBarrierCgToDeckEdge(pgsTypes::tboRight);

      ComputeBarrierLoadDistribution(pgsTypes::tboRight, cgOffset, RightExteriorBarrier, true);
   }

   // Right Sidewalk
   if(hasRightSw)
   {
      // centerline sidewalk is between dead load edges
      Float64 intEdge, extEdge;
      barriers->GetSidewalkDeadLoadEdges(pgsTypes::tboRight, &intEdge, &extEdge);

      ComputeSidewalkLoadDistribution(pgsTypes::tboRight, extEdge, intEdge, RightSidewalk, hasLeftSw);
   }

   // Right interior barrier
   if (hasRightInt)
   {
      Float64 cgOffset = barriers->GetInteriorBarrierCgToDeckEdge(pgsTypes::tboRight);

      ComputeBarrierLoadDistribution(pgsTypes::tboRight, cgOffset, RightInteriorBarrier, hasLeftInt);
   }
}

void pgsBarrierSidewalkLoadDistributionTool::ComputeBarrierLoadDistribution(pgsTypes::TrafficBarrierOrientation orientation, Float64 swBrOffset,
                                                                           BarrSwType barrswType, bool oppositeExists)
{
   // Loads can either be evenly distributed to all GMSW's, or to N nearest.
   // Check for easy case first
   if ( !DistributeBSWLoadEvenly(barrswType, oppositeExists) )
   {
      // Distribute to N nearest
      DistributeBSWLoadToNNearest(orientation, swBrOffset, barrswType);
   }
}

void pgsBarrierSidewalkLoadDistributionTool::ComputeSidewalkLoadDistribution(pgsTypes::TrafficBarrierOrientation orientation, Float64 extEdgeOffset, Float64 intEdgeOffset, BarrSwType barrswType, bool oppositeExists)
{
   // Loads can either be evenly distributed to all GMSW's, GMSW's under the sidewalk, or to N nearest.
   // Check for easy case first
   if ( !DistributeBSWLoadEvenly(barrswType, oppositeExists))
   {
      // See if we have more than m_nMaxDistributed GMSW's directly beneath the sidewalk
      if ( !DistributeSidewalkLoadUnderSw(orientation, extEdgeOffset, intEdgeOffset, barrswType) )
      {
         // Distribute to N nearest
         Float64 swOffset = (extEdgeOffset + intEdgeOffset)/2.0;
         DistributeBSWLoadToNNearest(orientation, swOffset, barrswType);
      }
   }
}

bool pgsBarrierSidewalkLoadDistributionTool::DistributeBSWLoadEvenly(BarrSwType barrswType, bool oppositeExists)
{
   // Check if loads are evenly distributed to all GMSW's - return true if so
   if (m_nMaxDistributed <= 0)
   {
      // Special case of no load distribution. Defaults take care of this
      return true;
   }
   else if ( (oppositeExists && m_SegmentLoadFractionData.m_TotalGMSWs/2 < m_nMaxDistributed) || m_SegmentLoadFractionData.m_TotalGMSWs <= m_nMaxDistributed)
   {
      // Distribute load evenly to all GMSW's
      m_SegmentLoadFractionData.m_GMSWsAppliedTo[barrswType] = m_SegmentLoadFractionData.m_TotalGMSWs;

      // Intersection points contains element data for each girder, use it to build
      // even distributions for each girder
      GMSWInterSectionIterator it(m_GMSWInterSectionPoints.begin());
      GMSWInterSectionIterator it_end(m_GMSWInterSectionPoints.end());
      while(it != it_end)
      {
         GirderIndexType igdr = it->m_Gdr; // Girder that GSMS lives on
         GlfData& rlfData = m_SegmentLoadFractionData.m_GirderLoadFractions[igdr];

         rlfData.GMSWs[barrswType]++;

         it++;
      }

      return true;
   }
   else
   {
      return false;
   }
}

void pgsBarrierSidewalkLoadDistributionTool::DistributeBSWLoadToNNearest(pgsTypes::TrafficBarrierOrientation orientation, Float64 bSwOffset, BarrSwType barrswType)
{
   // Load is distributed to N nearest girders
   m_SegmentLoadFractionData.m_GMSWsAppliedTo[barrswType] = m_nMaxDistributed;

   // Compute intersection with line tangent to deck along sidewalk or barrier and mid-span reference line
   WBFL::Geometry::Line2d barswLine;
   if (orientation == pgsTypes::tboLeft)
   {
      barswLine = m_LeftSlabEdgeLine;
      barswLine.Offset(-bSwOffset);
   }
   else
   {
      barswLine = m_RightSlabEdgeLine;
      barswLine.Offset(bSwOffset);
   }

   const auto barswIntersect = IntersectReferenceLine(barswLine);

   // Compute distances between barrer/sidewalk and all GMSW intersections
   std::vector<SwBDist> distances;
   distances.reserve(m_GMSWInterSectionPoints.size());

   for (const auto& sectionPoint : m_GMSWInterSectionPoints)
   {
      const Float64 dist = barswIntersect.Distance(sectionPoint.m_IntersectionPoint);
      distances.emplace_back(sectionPoint.m_Gdr, dist);
   }

   // We have distances. Now sort them to get N nearest GMSW's
   SwBDistComparer comp(orientation);
   std::sort(distances.begin(), distances.end(), comp);

   // Finally, add number of participating GMSW's N nearest
   ATLASSERT(m_nMaxDistributed < distances.size()); // logic break: if this happens, load should have been distributed evenly to all gmsw's

   IndexType nidxs = Min(distances.size(), m_nMaxDistributed);
   for (IndexType idx=0; idx<nidxs; idx++)
   {
      GirderIndexType igdr = distances[idx].m_Gdr;

      GlfData& rlfdata = m_SegmentLoadFractionData.m_GirderLoadFractions[igdr];

      rlfdata.GMSWs[barrswType]++;
   }
}

bool pgsBarrierSidewalkLoadDistributionTool::DistributeSidewalkLoadUnderSw(pgsTypes::TrafficBarrierOrientation orientation, Float64 extEdgeOffset, Float64 intEdgeOffset, BarrSwType barrswType)
{
   // Create a line tangent to the interior edge of the sidewalk
   Float64 sign;
   WBFL::Geometry::Line2d swLine;
   if (orientation == pgsTypes::tboLeft)
   {
      swLine = m_LeftSlabEdgeLine;
      swLine.Offset(-intEdgeOffset);
      sign = -1.0;
   }
   else
   {
      swLine = m_RightSlabEdgeLine;
      swLine.Offset(-intEdgeOffset);
      sign = 1.0;
   }

   // Any GMSW's outboard of the interior edge of the sidewalk are considered to be underneath the sidwalk.
   // This might be considered a bug if a girder is outboard of the exterior barrier and ends up picking up sw load? (to me, models should never be this way-rdp)
   std::vector<GirderIndexType> GMSWs_under_sidewalk;
   GMSWs_under_sidewalk.reserve(m_GMSWInterSectionPoints.size());

   for ( const auto& sectionPoint : m_GMSWInterSectionPoints)
   {
      Float64 offset = WBFL::Geometry::GeometricOperations::ShortestOffsetToPoint(swLine, sectionPoint.m_IntersectionPoint);

      offset *= sign; // compensate for left or right sidewalk

      if (0.0 <= offset)
      {
         GMSWs_under_sidewalk.push_back(sectionPoint.m_Gdr);
      }
   }

   // If we have more than m_nMaxDistributed GMSW's beneath the sidewalk, distribute the load evenly between them
   if (m_nMaxDistributed <= GMSWs_under_sidewalk.size())
   {
      m_SegmentLoadFractionData.m_GMSWsAppliedTo[barrswType] = GMSWs_under_sidewalk.size();

      std::vector<GirderIndexType>::iterator gsit(GMSWs_under_sidewalk.begin());
      std::vector<GirderIndexType>::iterator gsit_end(GMSWs_under_sidewalk.end());
      while(gsit!= gsit_end)
      {
         GirderIndexType igdr = *gsit;
         GlfData& rlfdata = m_SegmentLoadFractionData.m_GirderLoadFractions[igdr];
         rlfdata.GMSWs[barrswType]++;

         gsit++;
      }

      return true; // GSMW's under sidewalk controlled
   }
   else
   {
      return false; // some other distribution method must control
   }
}

void pgsBarrierSidewalkLoadDistributionTool::BuildGeometryModel()
{
   // clear out any old data
   m_GMSWInterSectionPoints.clear();

   auto bridge_desc = m_pIBridgeDesc.lock();
   auto bridge = m_pIBridge.lock();
   auto girder = m_pIGirder.lock();

   // Build geometry model data for current span so we can compute distances from sidewalks/barriers to girders
   // First build reference line at mid-span.
   // Use points intersecting the left and right edges of pier at mid-span
   const CPrecastSegmentData* pSegment = bridge_desc->GetPrecastSegmentData(CSegmentKey(m_GroupIdx,0,m_SegmentIdx));
   const CPierData2* pStartPier;
   const CPierData2* pEndPier;
   const CTemporarySupportData* pStartTS;
   const CTemporarySupportData* pEndTS;
   pSegment->GetSupport(pgsTypes::metStart,&pStartPier,&pStartTS);
   pSegment->GetSupport(pgsTypes::metEnd,  &pEndPier,  &pEndTS);

   Float64 startStation = (pStartPier ? pStartPier->GetStation() : pStartTS->GetStation());
   Float64 endStation   = (pEndPier   ? pEndPier->GetStation()   : pEndTS->GetStation());

   Float64 midStation = (startStation + endStation)/2.0;

   WBFL::COGO::Direction startDirection, endDirection; 
   if ( pStartPier )
   {
      startDirection = bridge->GetPierDirection(pStartPier->GetIndex());
   }
   else
   {
      startDirection = bridge->GetTemporarySupportDirection(pStartTS->GetIndex());
   }

   if ( pEndPier )
   {
      endDirection = bridge->GetPierDirection(pEndPier->GetIndex());
   }
   else
   {
      endDirection = bridge->GetTemporarySupportDirection(pEndTS->GetIndex());
   }


   Float64 startDirVal, endDirVal;
   startDirVal = startDirection.GetValue();
   endDirVal = endDirection.GetValue();

   Float64 midDirVal = (startDirVal + endDirVal)/2.0;

   WBFL::COGO::Direction midDirection;
   midDirection.SetValue(midDirVal);

   WBFL::Geometry::Point2d leftSlabEdgePoint, rightSlabEdgePoint;
   leftSlabEdgePoint = bridge->GetLeftSlabEdgePoint(midStation, midDirection, pgsTypes::pcLocal);
   rightSlabEdgePoint = bridge->GetRightSlabEdgePoint(midStation, midDirection, pgsTypes::pcLocal);

   m_RefLine.ThroughPoints(rightSlabEdgePoint, leftSlabEdgePoint);

   // Create tangent lines to deck by creating points slightly further along deck
   Float64 nextStation = midStation + WBFL::Units::ConvertToSysUnits(1.0,WBFL::Units::Measure::Feet);

   WBFL::Geometry::Point2d leftSlabEdgePoint1, rightSlabEdgePoint1;
   leftSlabEdgePoint1 = bridge->GetLeftSlabEdgePoint(nextStation, midDirection, pgsTypes::pcLocal);
   rightSlabEdgePoint1 = bridge->GetRightSlabEdgePoint(nextStation, midDirection, pgsTypes::pcLocal);

   m_LeftSlabEdgeLine.ThroughPoints( leftSlabEdgePoint,  leftSlabEdgePoint1);
   m_RightSlabEdgeLine.ThroughPoints(rightSlabEdgePoint, rightSlabEdgePoint1);

   // Next store intersection points between mid-span reference line and
   // all GMSSW's across span
   WBFL::Geometry::Line2d constrLine; // a reusable construction line

   GirderIndexType nGirders = bridge->GetGirderCount(m_GroupIdx);
   for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++)
   {
      CSegmentKey segmentKey(m_GroupIdx,gdrIdx,m_SegmentIdx);
      // Create line along girder CL
      auto [pntPier1, pntEnd1, pntBrg1, pntBrg2, pntEnd2, pntPier2] = girder->GetSegmentEndPoints(segmentKey, pgsTypes::pcLocal);

      constrLine.ThroughPoints(pntPier1, pntPier2);

      if ( m_DistType == pgsTypes::tbdGirder )
      {
         const auto inters = IntersectReferenceLine(constrLine);

         m_GMSWInterSectionPoints.emplace_back( gdrIdx, 0, inters );
      }
      else 
      {
         // need poi at mid girder
         Float64 gl = bridge->GetSegmentLength(segmentKey);
         const pgsPointOfInterest mid_poi(segmentKey, gl/2);

         if ( m_DistType == pgsTypes::tbdMatingSurface )
         {
            // get intersections for each mating surface
            MatingSurfaceIndexType nMatingSurfaces = girder->GetMatingSurfaceCount(segmentKey);
            for (MatingSurfaceIndexType msIdx = 0; msIdx < nMatingSurfaces; msIdx++)
            {
               Float64 offset = -1.0 * girder->GetMatingSurfaceLocation(mid_poi, msIdx);

               constrLine.Offset(offset); // move from cl of gider to ms location

               const auto inters = IntersectReferenceLine(constrLine);
               m_GMSWInterSectionPoints.emplace_back( gdrIdx, 0, inters );

               constrLine.Offset(-offset); // move back to original location
            }
         }
         else if ( m_DistType == pgsTypes::tbdWebs )
         {
            // get intersections for each web
            WebIndexType nWebs = girder->GetWebCount(segmentKey);
            for (MatingSurfaceIndexType webIdx = 0; webIdx < nWebs; webIdx++)
            {
               Float64 offset = -1.0 * girder->GetWebLocation(mid_poi, webIdx);

               constrLine.Offset(offset); // move from cl of gider to ms location

               const auto inters = IntersectReferenceLine(constrLine);
               m_GMSWInterSectionPoints.emplace_back( gdrIdx, 0, inters );

               constrLine.Offset(-offset); // move back to original location
            }
         }
      }
   }
}

WBFL::Geometry::Point2d pgsBarrierSidewalkLoadDistributionTool::IntersectReferenceLine(const WBFL::Geometry::Line2d& line) const
{
   WBFL::Geometry::Point2d point;
   if (WBFL::Geometry::GeometricOperations::Intersect(m_RefLine, line, &point) != 1)
   {
      // a girder or an edge of the deck runs along the line between the edges of the deck
      PGS_THROW_UNWIND(ModelHasErrors, _T("A girder or an edge of the deck doesn't cross the middle of the span"), { {_T("segment"), SEGMENT_LABEL(CSegmentKey(m_GroupIdx, 0, m_SegmentIdx))} });
   }
   return point;
}
