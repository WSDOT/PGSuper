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

#ifndef INCLUDED_DECKEDGEBUILDER_H_
#define INCLUDED_DECKEDGEBUILDER_H_

#include <CoordGeom/CoordGeom.h>
#include <PsgLib\BridgeDescription2.h>
#include <PsgLib\DeckPoint.h>

class CDeckEdgeBuilder
{
public:
   CDeckEdgeBuilder();
   ~CDeckEdgeBuilder();
   
   /// @brief Creates the paths of the left and right edge of deck
   std::pair<std::shared_ptr<WBFL::COGO::Path>,std::shared_ptr<WBFL::COGO::Path>> BuildDeckEdges(const CBridgeDescription2* pBridgeDesc,std::shared_ptr<const WBFL::COGO::Alignment> alignment);

private:
   const CBridgeDescription2* m_pBridgeDesc;
   int m_LeftEdgeState;
   int m_RightEdgeState;
   std::shared_ptr<const WBFL::COGO::Alignment> m_Alignment;
   std::vector<CDeckPoint> m_DeckPoints;
   IndexType m_DeckPointIdx;
   IndexType m_nDeckPoints;

   WBFL::Geometry::Point2d m_LeftLinearTransitionStartPoint;
   WBFL::Geometry::Point2d m_RightLinearTransitionStartPoint;

   std::shared_ptr<WBFL::COGO::Path> m_LeftPath, m_RightPath;
   std::shared_ptr<WBFL::COGO::CubicSpline> m_LeftSpline, m_RightSpline;

   // data for building the parallel sub-path
   Float64 m_LeftStartStation, m_RightStartStation;
   Float64 m_LeftOffset, m_RightOffset;

   void NextDeckPoint();
   
   int BeginSpline(WBFL::COGO::Path& path,const WBFL::Geometry::Point2d& point,std::shared_ptr<WBFL::COGO::CubicSpline>* pSpline,pgsTypes::DeckPointTransitionType transition,bool bLeft);
   int Spline(WBFL::COGO::Path& path,const WBFL::Geometry::Point2d& point,std::shared_ptr<WBFL::COGO::CubicSpline> spline,pgsTypes::DeckPointTransitionType transition);
   int EndSpline(WBFL::COGO::Path& path,const WBFL::Geometry::Point2d& point,std::shared_ptr<WBFL::COGO::CubicSpline>& spline,pgsTypes::DeckPointTransitionType transition,bool bLeft);

   int BeginParallel(Float64 station,Float64 offset,Float64* pStartStation,Float64* pOffset,pgsTypes::DeckPointTransitionType transition);
   int EndParallel(WBFL::COGO::Path& path,Float64 startStation,Float64 endStation,Float64 offset,pgsTypes::DeckPointTransitionType transition);

   int BeginLinearTransition(WBFL::COGO::Path& path, const WBFL::Geometry::Point2d& point, WBFL::Geometry::Point2d* pBeginPoint,pgsTypes::DeckPointTransitionType transition);
   int EndLinearTransition(WBFL::COGO::Path& path,const WBFL::Geometry::Point2d& point,const WBFL::Geometry::Point2d& beginPoint,pgsTypes::DeckPointTransitionType transition);

   Float64 GetAlignmentOffset(Float64 station);
};

#endif // INCLUDED_DECKEDGEBUILDER_H_