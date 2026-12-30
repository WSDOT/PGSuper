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

#include <CoordGeom/BridgeFramingGeometry.h>
#include <EAF/Broker.h>
#include <PsgLib\BridgeDescription2.h>

// Collection to store girder orientation angle and distance the girder layout line is shifted normal to itself to account 
// for the work point location and orientation angle.
struct GirderOrientationShift
{
   Float64 m_Orientation;
   Float64 m_LayoutLineShift; // distance normal to girder layout line

   GirderOrientationShift() :
      m_Orientation(0.0), m_LayoutLineShift(0.0)
   {
      ;
   }

   GirderOrientationShift(Float64 orientation, Float64 shift) :
      m_Orientation(orientation), m_LayoutLineShift(shift)
   {
      ;
   }
};
typedef std::map<CSegmentKey, GirderOrientationShift>  GirderOrientationCollection;

///////////////////////////////////////////////////////////////////////////////
// class CBridgeGeometryModelBuilder
//
// This is a utility class that creates Bridge Geometry models from the bridge description
//
// Using a factory class takes some of the code burden off of the bridge agent itself

class CBridgeGeometryModelBuilder
{
public:
   CBridgeGeometryModelBuilder();
   bool BuildBridgeGeometryModel(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CBridgeDescription2* pBridgeDesc,std::shared_ptr<const WBFL::COGO::Alignment> alignment,WBFL::COGO::BridgeFramingGeometry& bridgeGeometry, GirderOrientationCollection& coll);

protected:
   bool LayoutPiers(const CBridgeDescription2* pBridgeDesc,WBFL::COGO::BridgeFramingGeometry& bridgeGeometry);
   bool LayoutTemporarySupports(const CBridgeDescription2* pBridgeDesc,WBFL::COGO::BridgeFramingGeometry& bridgeGeometry);
   bool LayoutGirderLines(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CBridgeDescription2* pBridgeDesc,WBFL::COGO::BridgeFramingGeometry& bridgeGeometry, GirderOrientationCollection& coll);
   bool LayoutUniformGirderLines(std::shared_ptr<WBFL::EAF::Broker> pBroker, const CBridgeDescription2* pBridgeDesc,WBFL::COGO::BridgeFramingGeometry& bridgeGeometry, GirderOrientationCollection& coll);
   bool LayoutGeneralGirderLines(const CBridgeDescription2* pBridgeDesc,WBFL::COGO::BridgeFramingGeometry& bridgeGeometry, GirderOrientationCollection& coll);
   bool LayoutDiaphragmLines(const CBridgeDescription2* pBridgeDesc,WBFL::COGO::BridgeFramingGeometry& bridgeGeometry);

   // Resolves segment spacing from however it is input into an array of distances measured from the
   // alignment to the girder line, measured along the support direction.
   void ResolveSegmentSpacing(WBFL::COGO::BridgeFramingGeometry& bridgeGeometry, Float64 alignmentOffset,const CPrecastSegmentData* pSegment,std::vector<WBFL::Geometry::Point2d>* pStartPoints,std::vector<WBFL::Geometry::Point2d>* pEndPoints);
   Float64 ComputeGirderOrientation(pgsTypes::GirderOrientationType orientType, const CSplicedGirderData* pGirder, WBFL::COGO::BridgeFramingGeometry& bridgeGeometry, const WBFL::Geometry::Point2d& startPoint, const WBFL::Geometry::Point2d& endPoint);

   Float64 GetSkewAngle(const WBFL::COGO::Alignment& alignment,Float64 measureStation,const WBFL::COGO::Direction& measureDirection);
   Float64 GetLeftGirderOffset(const WBFL::COGO::Alignment& alignment, Float64 alignmentOffset, Float64 measureStation, const WBFL::COGO::Direction& measureDirection, const CGirderSpacing2* pSpacing);
   void GetSpacingDataAtPier(WBFL::COGO::BridgeFramingGeometry& bridgeGeometry,Float64 alignmentOffset,const CPierData2* pPier,pgsTypes::PierFaceType pierFace,Float64* pMeasureStation,WBFL::COGO::Direction* pMeasureDirection,WBFL::COGO::Direction* pSupportDirection,const CGirderSpacing2** ppSpacing);
   void GetSpacingDataAtTempSupport(WBFL::COGO::BridgeFramingGeometry& bridgeGeometry,Float64 alignmentOffset,const CTemporarySupportData* pTS,Float64* pMeasureStation,WBFL::COGO::Direction* pMeasureDirection,WBFL::COGO::Direction* pSupportDirection,const CGirderSpacing2** ppSpacing);

   void ResolveSegmentSpacing(WBFL::COGO::BridgeFramingGeometry& bridgeGeometry,
                              Float64 alignmentOffset,
                              Float64 startMeasureStation,
                              const WBFL::COGO::Direction& startMeasureDirection,
                              const WBFL::COGO::Direction& startSupportDirection,
                              const CGirderSpacing2* pStartSpacing,
                              Float64 endMeasureStation,
                              const WBFL::COGO::Direction& endMeasureDirection,
                              const WBFL::COGO::Direction& endSupportDirection,
                              const CGirderSpacing2* pEndSpacing,
                              std::vector<WBFL::Geometry::Point2d>* pStartPoints,
                              std::vector<WBFL::Geometry::Point2d>* pEndPoints);

   void GetPierID(const CPrecastSegmentData* pSegment,PierIDType* pStartID,PierIDType* pEndID);
   std::pair<WBFL::COGO::Angle,WBFL::COGO::Direction> GetPierDirection(const WBFL::COGO::Alignment& alignment,const CPierData2* pPier);
   std::pair<WBFL::COGO::Angle,WBFL::COGO::Direction> GetTempSupportDirection(const WBFL::COGO::Alignment& alignment,const CTemporarySupportData* pTS);
   std::pair<WBFL::COGO::Angle,WBFL::COGO::Direction> GetSkewAndDirection(const WBFL::COGO::Alignment& alignment,Float64 station,LPCTSTR strOrientation);

   const CGirderGroupData* GetGirderGroup(const CGirderSpacing2* pSpacing);
   void GetGirderWidth(const CSplicedGirderData* pGirder,pgsTypes::MemberEndType endType,Float64* pLeft,Float64* pRight);

   // Gets the pier line properties based on girder spacing, measured along the CL pier
   void GetPierLineProperties(const CBridgeDescription2* pBridgeDesc,const CGirderSpacing2* pSpacing,Float64 skewAngle,Float64* pWidth,Float64* pOffset);

};