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

#include <array>

class IBridgeDescription;
class IBridge;
class IGirder;
class IBarriers;


/// @brief  Encapsulates the geometry computations for distributin of barrier and sidewalk loads for a given span
class pgsBarrierSidewalkLoadDistributionTool 
{
public:
   pgsBarrierSidewalkLoadDistributionTool(std::weak_ptr<IBridgeDescription> pBridgeDesc, std::weak_ptr<IBridge> pBridge, std::weak_ptr<IGirder> pGirder, std::weak_ptr<IBarriers> pBarriers);
   ~pgsBarrierSidewalkLoadDistributionTool() = default;

   void Initialize(GroupIndexType grpIdx, SegmentIndexType segIdx, pgsTypes::TrafficBarrierDistribution distType, GirderIndexType nMaxDistributed);

   void GetTrafficBarrierLoadFraction(GirderIndexType gdrIdx,
                                      Float64* pFraExtLeft, Float64* pFraIntLeft,
                                      Float64* pFraExtRight,Float64* pFraIntRight);

   void GetSidewalkLoadFraction(GirderIndexType gdrIdx, Float64* pFraSwLeft, Float64* pFraSwRight);

private:
   // GMSWs array below is indexed by these enum's
   enum BarrSwType {LeftExteriorBarrier, LeftSidewalk, LeftInteriorBarrier,
                    RightExteriorBarrier, RightSidewalk, RightInteriorBarrier,
                    BarrSwSize};

   void Compute();
   void BuildGeometryModel();
   void ComputeBarrierLoadDistribution(pgsTypes::TrafficBarrierOrientation orientation, Float64 BrOffset, BarrSwType barrswType, bool oppositeExists);
   void ComputeSidewalkLoadDistribution(pgsTypes::TrafficBarrierOrientation orientation, Float64 extEdgeOffset, Float64 intEdgeOffset, BarrSwType barrswType, bool oppositeExists);
   bool DistributeBSWLoadEvenly(BarrSwType barrswType, bool oppositeExists);
   bool DistributeSidewalkLoadUnderSw(pgsTypes::TrafficBarrierOrientation orientation, Float64 extEdgeOffset, Float64 intEdgeOffset, BarrSwType barrswType);
   void DistributeBSWLoadToNNearest(pgsTypes::TrafficBarrierOrientation orientation, Float64 bSwOffset, BarrSwType barrswType);

private:
   GroupIndexType m_GroupIdx;
   SegmentIndexType m_SegmentIdx;
   pgsTypes::TrafficBarrierDistribution m_DistType;
   GirderIndexType m_nMaxDistributed;

   bool m_DidCompute;

   // Weak reference to interface pointers
   std::weak_ptr<IBridgeDescription> m_pIBridgeDesc;
   std::weak_ptr<IBridge> m_pIBridge;
   std::weak_ptr<IGirder> m_pIGirder;
   std::weak_ptr<IBarriers> m_pIBarriers;

   /////////////////////////////////////////////////////////////////////////////////////////////
   // The data structures below store the number of load fractions that go to each girder in a 
   // given span.
   struct GlfData
   {
      // # of GMSWs (Girders, Mating Surfaces, or Webs) loaded by this load on this girder
      std::array<IndexType,BarrSwSize> GMSWs; // each value in array is number of loadings for given sw/bar on this girder

      GlfData()
      {
         // zero loads to start with
         GMSWs.fill(0);
      }
   };

   struct SegmentLoadFractionData
   {
      IndexType m_TotalGMSWs;     // Total Girder, mating surface, or webs in this span
      std::array<IndexType,BarrSwSize> m_GMSWsAppliedTo; // Girder, mating surface, or webs that load is disributed to for this sw/bar
      std::vector<GlfData> m_GirderLoadFractions; // number of GMSW's loaded for indiv girders

      SegmentLoadFractionData()
      {
         Init();
      }

      void Init()
      {
         m_TotalGMSWs = 0;
         m_GMSWsAppliedTo.fill(0);
         m_GirderLoadFractions.clear();
      }
   };

   SegmentLoadFractionData m_SegmentLoadFractionData;

   /////////////////////////////////////////////////////////////////////////////////////////////
   // The data below defines the geometry model used to find the N nearest girders to GMSW's
   WBFL::Geometry::Line2d m_RefLine; // line bisecting through mid-span of our span
   WBFL::Geometry::Line2d m_LeftSlabEdgeLine, m_RightSlabEdgeLine; // Lines tangent to slab edges at intersections to m_RefLine on left and right side of bridge

   // List of points where GMSW lines intersect m_RefLine
   struct GMSWInterSectionPoint
   {
      GirderIndexType m_Gdr; // Girder where intersection occurs
      IndexType m_MsW;       // Index of web or mating surface on this girder that's intersected
      WBFL::Geometry::Point2d m_IntersectionPoint;

      GMSWInterSectionPoint(GirderIndexType gdr, IndexType msw, WBFL::Geometry::Point2d intersectionPoint):
         m_Gdr(gdr), m_MsW(msw), m_IntersectionPoint(intersectionPoint)
      {;}
   };

   // Finds the point where a line crosses m_RefLine
   WBFL::Geometry::Point2d IntersectReferenceLine(const WBFL::Geometry::Line2d& line) const;

   std::vector<GMSWInterSectionPoint> m_GMSWInterSectionPoints;
   typedef std::vector<GMSWInterSectionPoint>::iterator GMSWInterSectionIterator;


private:

};
