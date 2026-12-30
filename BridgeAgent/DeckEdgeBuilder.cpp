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
#include "BridgeAgent.h"
#include "DeckEdgeBuilder.h"
#include <PsgLib/PGSExceptions.h>

CDeckEdgeBuilder::CDeckEdgeBuilder()
{
}

CDeckEdgeBuilder::~CDeckEdgeBuilder()
{
}

std::pair<std::shared_ptr<WBFL::COGO::Path>,std::shared_ptr<WBFL::COGO::Path>> CDeckEdgeBuilder::BuildDeckEdges(const CBridgeDescription2* pBridgeDesc,std::shared_ptr<const WBFL::COGO::Alignment> alignment)
{
   m_pBridgeDesc = pBridgeDesc;
   m_Alignment   = alignment;

   const CDeckDescription2* pDeck = m_pBridgeDesc->GetDeckDescription();
   m_DeckPoints = pDeck->DeckEdgePoints;
   if (m_DeckPoints.empty())
   {
      // a deck always has an edge point in the program, but a file can have one without
      PGS_THROW_UNWIND(ModelHasErrors, _T("The deck doesn't have edge points. Define the edges of the deck."));
   }

   Float64 startPierStation = m_pBridgeDesc->GetPier(0)->GetStation();
   Float64 lastPierStation  = m_pBridgeDesc->GetPier(m_pBridgeDesc->GetPierCount()-1)->GetStation();

   if ( startPierStation < m_DeckPoints.front().Station )
   {
      // if the first deck point is after the start of the bridge,
      // create deck point that makes the deck edge parallel to the alignment
      // from the start of the bridge to the first deck point
      CDeckPoint dp;
      dp = m_DeckPoints.front();
      dp.Station = startPierStation;
      dp.LeftTransitionType  = pgsTypes::dptParallel;
      dp.RightTransitionType = pgsTypes::dptParallel;

      // insert before start of collection
      m_DeckPoints.insert(m_DeckPoints.begin(),dp);
   }

   if ( m_DeckPoints.back().Station < lastPierStation )
   {
      // if the last deck point is before the end of the bridge
      // create a deck point at the end of the bridge
      CDeckPoint dp;
      dp = m_DeckPoints.back();
      dp.Station = lastPierStation;
      dp.LeftTransitionType  = pgsTypes::dptLinear;
      dp.RightTransitionType = pgsTypes::dptLinear;

      // make the previous point have a parallel transition to the point at the end of the bridge
      m_DeckPoints.back().LeftTransitionType  = pgsTypes::dptParallel;
      m_DeckPoints.back().RightTransitionType = pgsTypes::dptParallel;

      m_DeckPoints.push_back(dp);
   }

   if (m_DeckPoints.size() < 2)
   {
      // we need a minimum of 2 points to defined the deck
      ASSERT(m_DeckPoints.size() == 1);
      CDeckPoint dp = m_DeckPoints.back();
      dp.Station += lastPierStation;
      dp.LeftTransitionType = pgsTypes::dptLinear;
      dp.RightTransitionType = pgsTypes::dptLinear;
      ASSERT(m_DeckPoints.back().Station < dp.Station); // don't want the deck points to be out of order or at the same location

      // make the previous point have a parallel transition to the point at the end of the bridge
      m_DeckPoints.back().LeftTransitionType = pgsTypes::dptParallel;
      m_DeckPoints.back().RightTransitionType = pgsTypes::dptParallel;

      m_DeckPoints.push_back(dp);
   }

   // start state
   m_LeftEdgeState  = -1;
   m_RightEdgeState = -1;

   m_LeftPath = WBFL::COGO::Path::Create();
   m_RightPath = WBFL::COGO::Path::Create();

   m_nDeckPoints = m_DeckPoints.size();
   for ( m_DeckPointIdx = 0; m_DeckPointIdx < m_nDeckPoints; m_DeckPointIdx++ )
   {
      NextDeckPoint();
   }

   return { std::move(m_LeftPath), std::move(m_RightPath) };
}

void CDeckEdgeBuilder::NextDeckPoint()
{
   CDeckPoint deckPoint = m_DeckPoints[m_DeckPointIdx];
   pgsTypes::DeckPointTransitionType leftTransition  = deckPoint.LeftTransitionType;
   pgsTypes::DeckPointTransitionType rightTransition = deckPoint.RightTransitionType;

   // Locate the deck edge points in X-Y space
   const auto alignmentNormal = m_Alignment->GetNormal(deckPoint.Station);

   Float64 left_offset;
   Float64 right_offset;

   if ( deckPoint.MeasurementType == pgsTypes::omtAlignment )
   {
      // deck edge is measured from the alignment
      left_offset  =  deckPoint.LeftEdge;
      right_offset = -deckPoint.RightEdge;
   }
   else
   {
      // deck edge is measured from the CL bridge. compute the offsets from the alignment
      Float64 alignment_offset = m_pBridgeDesc->GetAlignmentOffset();
      left_offset  =  deckPoint.LeftEdge - alignment_offset;
      right_offset = -deckPoint.RightEdge - alignment_offset;
   }

   const auto left_point = m_Alignment->LocatePoint(deckPoint.Station,WBFL::COGO::OffsetType::AlongDirection,-left_offset,alignmentNormal);
   const auto right_point = m_Alignment->LocatePoint(deckPoint.Station,WBFL::COGO::OffsetType::AlongDirection,-right_offset,alignmentNormal);

   if ( m_LeftEdgeState < 0 )
   {
      if ( deckPoint.LeftTransitionType == pgsTypes::dptLinear )
      {
         m_LeftEdgeState = BeginLinearTransition(*m_LeftPath,left_point, &m_LeftLinearTransitionStartPoint,deckPoint.LeftTransitionType);
      }
      else if ( deckPoint.LeftTransitionType == pgsTypes::dptSpline )
      {
         m_LeftEdgeState = BeginSpline(*m_LeftPath,left_point,&m_LeftSpline,deckPoint.LeftTransitionType,true/*left*/);
      }
      else if ( deckPoint.LeftTransitionType == pgsTypes::dptParallel )
      {
         m_LeftEdgeState = BeginParallel(deckPoint.Station,left_offset,&m_LeftStartStation,&m_LeftOffset,deckPoint.LeftTransitionType);
      }
   }
   else if ( m_LeftEdgeState == pgsTypes::dptLinear )
   {
      // currently in linear transition state
      // end linear transition
      m_LeftEdgeState = EndLinearTransition(*m_LeftPath,left_point, m_LeftLinearTransitionStartPoint,deckPoint.LeftTransitionType);

      // state change
      if ( m_LeftEdgeState == pgsTypes::dptLinear )
      {
         m_LeftEdgeState = BeginLinearTransition(*m_LeftPath,left_point, &m_LeftLinearTransitionStartPoint,deckPoint.LeftTransitionType);
      }
      else if ( m_LeftEdgeState == pgsTypes::dptSpline )
      {
         m_LeftEdgeState = BeginSpline(*m_LeftPath,left_point,&m_LeftSpline,deckPoint.LeftTransitionType,true/*left*/);
      }
      else if ( m_LeftEdgeState == pgsTypes::dptParallel )
      {
         m_LeftEdgeState = BeginParallel(deckPoint.Station,left_offset,&m_LeftStartStation,&m_LeftOffset,deckPoint.LeftTransitionType);
      }
   }
   else if ( m_LeftEdgeState == pgsTypes::dptSpline )
   {
      // currently in spline state
      if ( deckPoint.LeftTransitionType != pgsTypes::dptSpline )
      {
         // end spline
         m_LeftEdgeState = EndSpline(*m_LeftPath,left_point,m_LeftSpline,deckPoint.LeftTransitionType,true/*left*/);
      }

      if ( m_LeftEdgeState == pgsTypes::dptLinear )
      {
         // moving into a linear transitions. 
         m_LeftEdgeState = BeginLinearTransition(*m_LeftPath, left_point, &m_LeftLinearTransitionStartPoint, deckPoint.LeftTransitionType);
      }
      else if ( m_LeftEdgeState == pgsTypes::dptParallel )
      {
         // moving into a parallel transition state
         m_LeftEdgeState = BeginParallel(deckPoint.Station,left_offset,&m_LeftStartStation,&m_LeftOffset,deckPoint.LeftTransitionType);
      }
      else if ( m_LeftEdgeState == pgsTypes::dptSpline )
      {
         // still in a spline state, capture the spline point
         m_LeftEdgeState = Spline(*m_LeftPath,left_point,m_LeftSpline,deckPoint.LeftTransitionType);
      }
   }
   else if ( m_LeftEdgeState == pgsTypes::dptParallel )
   {
      // currently in parallel state
      if ( deckPoint.LeftTransitionType != pgsTypes::dptParallel )
      {
         m_LeftEdgeState = EndParallel(*m_LeftPath,m_LeftStartStation,deckPoint.Station,m_LeftOffset,deckPoint.LeftTransitionType);
      }

      if ( m_LeftEdgeState == pgsTypes::dptLinear )
      {
         // moving into a linear transitions. 
         // capture the point at the end of the parallel section
         m_LeftEdgeState = BeginLinearTransition(*m_LeftPath,left_point, &m_LeftLinearTransitionStartPoint,deckPoint.LeftTransitionType);
      }
      else if ( m_LeftEdgeState == pgsTypes::dptSpline )
      {
         // beginning a spline state
         m_LeftEdgeState = BeginSpline(*m_LeftPath,left_point,&m_LeftSpline,deckPoint.LeftTransitionType,true/*left*/);
      }
      else if ( m_LeftEdgeState == pgsTypes::dptParallel )
      {
         // still in a parallel state. there is nothing to do
      }
   }


////////////   
   

   if ( m_RightEdgeState < 0 )
   {
      if ( deckPoint.RightTransitionType == pgsTypes::dptLinear )
      {
         m_RightEdgeState = BeginLinearTransition(*m_RightPath,right_point, &m_RightLinearTransitionStartPoint,deckPoint.RightTransitionType);
      }
      else if ( deckPoint.RightTransitionType == pgsTypes::dptSpline )
      {
         m_RightEdgeState = BeginSpline(*m_RightPath,right_point,&m_RightSpline,deckPoint.RightTransitionType,false/*right*/);
      }
      else if ( deckPoint.RightTransitionType == pgsTypes::dptParallel )
      {
         m_RightEdgeState = BeginParallel(deckPoint.Station,right_offset,&m_RightStartStation,&m_RightOffset,deckPoint.RightTransitionType);
      }
   }
   else if ( m_RightEdgeState == pgsTypes::dptLinear )
   {
      // currently in linear transition state
      // end linear transition
      m_RightEdgeState = EndLinearTransition(*m_RightPath,right_point, m_RightLinearTransitionStartPoint,deckPoint.RightTransitionType);

      // state change
      if ( m_RightEdgeState == pgsTypes::dptLinear )
      {
         m_RightEdgeState = BeginLinearTransition(*m_RightPath,right_point, &m_RightLinearTransitionStartPoint,deckPoint.RightTransitionType);
      }
      else if ( m_RightEdgeState == pgsTypes::dptSpline )
      {
         m_RightEdgeState = BeginSpline(*m_RightPath,right_point,&m_RightSpline,deckPoint.RightTransitionType,false/*right*/);
      }
      else if ( m_RightEdgeState == pgsTypes::dptParallel )
      {
         m_RightEdgeState = BeginParallel(deckPoint.Station,right_offset,&m_RightStartStation,&m_RightOffset,deckPoint.RightTransitionType);
      }
   }
   else if ( m_RightEdgeState == pgsTypes::dptSpline )
   {
      // currently in spline state
      if ( deckPoint.RightTransitionType != pgsTypes::dptSpline )
      {
         // end spline
         m_RightEdgeState = EndSpline(*m_RightPath,right_point,m_RightSpline,deckPoint.RightTransitionType,false/*right*/);
      }

      if ( m_RightEdgeState == pgsTypes::dptLinear )
      {
         // moving into a linear transitions. 
         m_RightEdgeState = BeginLinearTransition(*m_RightPath, right_point, &m_RightLinearTransitionStartPoint, deckPoint.RightTransitionType);
      }
      else if ( m_RightEdgeState == pgsTypes::dptParallel )
      {
         // moving into a parallel transition state
         m_RightEdgeState = BeginParallel(deckPoint.Station,right_offset,&m_RightStartStation,&m_RightOffset,deckPoint.RightTransitionType);
      }
      else if ( m_RightEdgeState == pgsTypes::dptSpline )
      {
         // still in a spline state, capture the spline point
         m_RightEdgeState = Spline(*m_RightPath,right_point,m_RightSpline,deckPoint.RightTransitionType);
      }
   }
   else if ( m_RightEdgeState == pgsTypes::dptParallel )
   {
      // currently in parallel state
      if ( deckPoint.RightTransitionType != pgsTypes::dptParallel )
      {
         m_RightEdgeState = EndParallel(*m_RightPath,m_RightStartStation,deckPoint.Station,m_RightOffset,deckPoint.RightTransitionType);
      }

      if ( m_RightEdgeState == pgsTypes::dptLinear )
      {
         // moving into a linear transitions. 
         // capture the point at the end of the parallel section
         m_RightEdgeState = BeginLinearTransition(*m_RightPath,right_point, &m_RightLinearTransitionStartPoint,deckPoint.RightTransitionType);
      }
      else if ( m_RightEdgeState == pgsTypes::dptSpline )
      {
         // beginning a spline state
         m_RightEdgeState = BeginSpline(*m_RightPath,right_point,&m_RightSpline,deckPoint.RightTransitionType,false/*right*/);
      }
      else if ( m_RightEdgeState == pgsTypes::dptParallel )
      {
         // still in a parallel state. there is nothing to do
      }
   }
}

int CDeckEdgeBuilder::BeginSpline(WBFL::COGO::Path& path,const WBFL::Geometry::Point2d& point,std::shared_ptr<WBFL::COGO::CubicSpline>* pSpline,pgsTypes::DeckPointTransitionType transition,bool bLeft)
{
   ATLASSERT( *pSpline == nullptr );

   auto spline = WBFL::COGO::CubicSpline::Create();
   *pSpline = spline;
   spline->AddPoint(point);

   const CDeckPoint& deckPoint = m_DeckPoints[m_DeckPointIdx];
   pgsTypes::DeckPointTransitionType prevTransition;
   if (m_DeckPointIdx == 0 )
   {
      prevTransition = pgsTypes::dptParallel;
   }
   else
   {
      const CDeckPoint& prevDeckPoint = m_DeckPoints[m_DeckPointIdx-1];
      prevTransition = (bLeft ? prevDeckPoint.LeftTransitionType : prevDeckPoint.RightTransitionType);
   }

   WBFL::COGO::Direction tangent;
   if ( m_DeckPointIdx == 0 || prevTransition == pgsTypes::dptParallel )
   {
      // the deck edge description starts with a curve so make the tangent parallel the alignment
      tangent = m_Alignment->GetBearing(deckPoint.Station);
   }
   else
   {
      // get the tangent direction from the path element before the start of the spline
      const auto& path_element = *path.GetPathElement(path.GetPathElementCount() - 1);
      tangent = path_element.GetBearing(path_element.GetLength());
   }
   spline->SetStartDirection(tangent);

   return transition;
}

int CDeckEdgeBuilder::Spline(WBFL::COGO::Path& path,const WBFL::Geometry::Point2d& point,std::shared_ptr<WBFL::COGO::CubicSpline> spline,pgsTypes::DeckPointTransitionType transition)
{
   ATLASSERT(spline != nullptr );
   spline->AddPoint(point);
   return transition;
}

int CDeckEdgeBuilder::EndSpline(WBFL::COGO::Path& path,const WBFL::Geometry::Point2d& point,std::shared_ptr<WBFL::COGO::CubicSpline>& spline,pgsTypes::DeckPointTransitionType transition,bool bLeft)
{
   ATLASSERT(spline != nullptr );

   spline->AddPoint(point);

   CDeckPoint deckPoint = m_DeckPoints[m_DeckPointIdx];

   WBFL::COGO::Direction tangent;
   // get the bearing at the end of the spline
   if ( m_DeckPointIdx == m_nDeckPoints-1 || transition == pgsTypes::dptParallel )
   {
      // this is the last point or the transition to next is parallel
      // make the curve tangent parallel the alignment
      tangent = m_Alignment->GetBearing(deckPoint.Station);
   }
   else
   {
      // get the next point and use it with the current point to determine a bearing
      const CDeckPoint& nextDeckPoint = m_DeckPoints[m_DeckPointIdx+1];

      // Locate the deck edge points in X-Y space
      const auto nextAlignmentNormal = m_Alignment->GetNormal(nextDeckPoint.Station);

      // does alignment offset need to be considered if measured from alignment?
      Float64 offset = (bLeft ? nextDeckPoint.LeftEdge : -nextDeckPoint.RightEdge);

      const auto next_point = m_Alignment->LocatePoint(nextDeckPoint.Station,WBFL::COGO::OffsetType::AlongDirection,-offset,nextAlignmentNormal);

      tangent = WBFL::COGO::COGO::MeasureDirection(point, next_point);
   }
   spline->SetEndDirection(tangent);
   path.AddPathElement(spline);
   spline = nullptr; // the next spline is a new one

   return (m_DeckPointIdx == m_nDeckPoints - 1 ? -1 : transition);
}

int CDeckEdgeBuilder::BeginParallel(Float64 station,Float64 offset,Float64* pStartStation,Float64* pOffset,pgsTypes::DeckPointTransitionType transition)
{
   *pStartStation = station;
   *pOffset = offset;
   return transition;
}

int CDeckEdgeBuilder::EndParallel(WBFL::COGO::Path& path,Float64 startStation,Float64 endStation,Float64 offset,pgsTypes::DeckPointTransitionType transition)
{
   const auto subPath = m_Alignment->CreateSubpath(startStation,endStation);
   for (const auto& element : subPath->CreateOffsetPath(-offset))
   {
      path.AddPathElement(element->Clone());
   }

   return (m_DeckPointIdx == m_nDeckPoints - 1 ? -1 : transition);
}

int CDeckEdgeBuilder::BeginLinearTransition(WBFL::COGO::Path& path, const WBFL::Geometry::Point2d& point, WBFL::Geometry::Point2d* pBeginPoint, pgsTypes::DeckPointTransitionType transition)
{
   *pBeginPoint = point;
   return (m_DeckPointIdx == m_nDeckPoints - 1 ? -1 : transition);
}

int CDeckEdgeBuilder::EndLinearTransition(WBFL::COGO::Path& path,const WBFL::Geometry::Point2d& point,const WBFL::Geometry::Point2d& beginPoint,pgsTypes::DeckPointTransitionType transition)
{
   path.AddPathElement(WBFL::COGO::PathSegment::Create(beginPoint, point));
   return (m_DeckPointIdx == m_nDeckPoints-1 ? -1 : transition);
}

Float64 CDeckEdgeBuilder::GetAlignmentOffset(Float64 station)
{
   return m_pBridgeDesc->GetAlignmentOffset();
}
