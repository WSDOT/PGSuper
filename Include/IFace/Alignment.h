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

#ifndef INCLUDED_IFACE_ALIGNMENT_H_
#define INCLUDED_IFACE_ALIGNMENT_H_

// SYSTEM INCLUDES
//
#include <PGSuperTypes.h>
#include <CoordGeom/CoordGeom.h>
#include <GeomModel/GeomModel.h>
#include <optional>

// PROJECT INCLUDES
//

// LOCAL INCLUDES
//

// FORWARD DECLARATIONS
//

// MISCELLANEOUS
//

typedef struct HCURVESTATIONS
{
   Float64 TSStation;
   Float64 SPI1Station; // Entry Spiral PI
   Float64 SCStation;
   Float64 PIStation;
   Float64 CSStation;
   Float64 SPI2Station; // Exit Spiral PI
   Float64 STStation;
} HCURVESTATIONS;

/*****************************************************************************
INTERFACE
   IRoadway

   Interface to get alignment information.

DESCRIPTION
   Interface to get alignment information.
*****************************************************************************/
// {AB9CDAA6-022D-11d3-8926-006097C68A9C}
DEFINE_GUID(IID_IRoadway, 
0xab9cdaa6, 0x22d, 0x11d3, 0x89, 0x26, 0x0, 0x60, 0x97, 0xc6, 0x8a, 0x9c);
class IRoadway
{
public:
   // Gets the station, elevation, profile grade and coordinate of the start point of the alignment. The start point
   // is assumed to be at lessor station of the 1/n of the first span length before the first pier and
   // the least station of any alignment, profile, or cross section entry. The actual alignment has
   // infinite length, this method gives a reasonable starting point when a finite
   // alignment length is needed.
   virtual WBFL::Geometry::Point2d GetStartPoint(Float64 n,Float64* pStartStation,Float64* pStartElevation,Float64* pGrade) const = 0;

   // Gets the station, elevation, profile grade and coordinate of the end point of the alignment. The end point
   // is assumed to be at greater station of the 1/n of the last span length after the last pier and
   // the greatest station of any alignment, profile, or cross section entry. The actual alignment has
   // infinite length, this method gives a reasonable starting point when a finite
   // alignment length is needed.
   virtual WBFL::Geometry::Point2d GetEndPoint(Float64 n,Float64* pEndStation,Float64* pEndElevation,Float64* pGrade) const = 0;

   // Returns the cross slope
   virtual Float64 GetSlope(Float64 station,Float64 offset) const = 0;

   virtual Float64 GetProfileGrade(Float64 station) const = 0;
   virtual Float64 GetElevation(Float64 station,Float64 offset) const = 0;
   virtual WBFL::COGO::Direction GetBearing(Float64 station) const = 0;
   virtual WBFL::COGO::Direction GetBearingNormal(Float64 station) const = 0;
   virtual WBFL::Geometry::Point2d GetPoint(Float64 station,Float64 offset,const std::optional<WBFL::COGO::Direction>& pBearing,pgsTypes::PlanCoordinateType pcType) const = 0;
   virtual void GetStationAndOffset(pgsTypes::PlanCoordinateType pcType,const WBFL::Geometry::Point2d& point,Float64* pStation,Float64* pOffset) const = 0;

   ////////////////////////
   // Horizontal Curves
   ////////////////////////

   // Returns number of horizontal curves 
   virtual IndexType GetCurveCount() const = 0;

   // Returns a horizontal curve object.
   virtual std::shared_ptr<const WBFL::COGO::CompoundCurve> GetCurve(IndexType hcIdx, pgsTypes::PlanCoordinateType pcType) const = 0;

   // Returns the stations of key points for a horizontal curve
   virtual HCURVESTATIONS GetCurveStations(IndexType hcIdx) const = 0;

   virtual IndexType GetVertCurveCount() const = 0;
   virtual std::shared_ptr<const WBFL::COGO::VerticalCurve> GetVertCurve(IndexType idx) const = 0;

   // returns the points along the roadway surface for a line at the specified station and a skew angle relative to the left alignment normal
   // the x value is the alignment offset, and the y value is the elevation of the surface
   virtual std::vector<WBFL::Geometry::Point2d> GetRoadwaySurface(Float64 station,const WBFL::COGO::Angle& skewAngle) const = 0;

   // returns number of crown points along alignment
   virtual IndexType GetCrownPointIndexCount(Float64 station) const = 0;

   // returns the ridge point index of the alignment
   virtual IndexType GetAlignmentPointIndex(Float64 station) const = 0;

   // returns the offset from the alignment point to the specified ridge point
   virtual Float64 GetAlignmentOffset(IndexType ridgePointIdx, Float64 station) const = 0;

   // returns the ridge point index for the profile grade line
   virtual IndexType GetProfileGradeLineIndex(Float64 station) const = 0;

   // returns the offset from the profile grade line to the specified ridge point
   virtual Float64 GetProfileGradeLineOffset(IndexType ridgePointIdx, Float64 station) const = 0;
};


/*****************************************************************************
INTERFACE
   IGeometry

   Interface to compute geometric information
*****************************************************************************/
// {F013DA5F-708F-461b-9905-8BA164A436FA}
DEFINE_GUID(IID_IGeometry, 
0xf013da5f, 0x708f, 0x461b, 0x99, 0x5, 0x8b, 0xa1, 0x64, 0xa4, 0x36, 0xfa);
class IGeometry
{
public:
   // These functions throw WBFL::COGO::XCoordGeom when there is no solution, such as two parallel lines that never intersect
   // Measure
   virtual WBFL::COGO::Angle Angle(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& vertex,const WBFL::Geometry::Point2d& to) const = 0;
   virtual Float64 Area(const std::vector<WBFL::Geometry::Point2d>& points) const = 0;
   virtual Float64 Distance(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to) const = 0;
   virtual WBFL::COGO::Direction Direction(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to) const = 0;
   virtual std::pair<Float64,WBFL::COGO::Direction> Inverse(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to) const = 0;

   // Locate
   virtual WBFL::Geometry::Point2d ByDistAngle(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to,Float64 dist,const WBFL::COGO::Angle& angle,Float64 offset) const = 0;
   virtual WBFL::Geometry::Point2d ByDistDefAngle(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to,Float64 dist,const WBFL::COGO::Angle& defAngle,Float64 offset) const = 0;
   virtual WBFL::Geometry::Point2d ByDistDir(const WBFL::Geometry::Point2d& from,Float64 dist,const WBFL::COGO::Direction& direction,Float64 offset) const = 0;
   virtual WBFL::Geometry::Point2d PointOnLine(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to,Float64 dist,Float64 offset) const = 0;
   virtual std::pair<WBFL::Geometry::Point2d,WBFL::Geometry::Point2d> ParallelLineByPoints(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to,Float64 offset) const = 0;
   virtual WBFL::Geometry::LineSegment2d ParallelLineSegment(const WBFL::Geometry::LineSegment2d& segment,Float64 offset) const = 0;

   // Intersect
   virtual WBFL::Geometry::Point2d Bearings(const WBFL::Geometry::Point2d& p1,const WBFL::COGO::Direction& dir1,Float64 offset1,const WBFL::Geometry::Point2d& p2,const WBFL::COGO::Direction& dir2,Float64 offset2) const = 0;
   virtual WBFL::Geometry::Point2d BearingCircle(const WBFL::Geometry::Point2d& p1,const WBFL::COGO::Direction& direction,Float64 offset,const WBFL::Geometry::Point2d& center,Float64 radius,const WBFL::Geometry::Point2d& nearest) const = 0;
   virtual WBFL::Geometry::Point2d Circles(const WBFL::Geometry::Point2d& p1,Float64 r1,const WBFL::Geometry::Point2d& p2,Float64 r2,const WBFL::Geometry::Point2d& nearest) const = 0;
   virtual WBFL::Geometry::Point2d LineByPointsCircle(const WBFL::Geometry::Point2d& p1,const WBFL::Geometry::Point2d& p2,Float64 offset,const WBFL::Geometry::Point2d& center,Float64 radius,const WBFL::Geometry::Point2d& nearest) const = 0;
   virtual WBFL::Geometry::Point2d LinesByPoints(const WBFL::Geometry::Point2d& p11,const WBFL::Geometry::Point2d& p12,Float64 offset1,const WBFL::Geometry::Point2d& p21,const WBFL::Geometry::Point2d& p22,Float64 offset2) const = 0;
   virtual WBFL::Geometry::Point2d Lines(const WBFL::Geometry::LineSegment2d& l1,Float64 offset1,const WBFL::Geometry::LineSegment2d& l2,Float64 offset2) const = 0;
   virtual WBFL::Geometry::Point2d LineSegmentCircle(const WBFL::Geometry::LineSegment2d& segment,Float64 offset,const WBFL::Geometry::Point2d& center,Float64 radius,const WBFL::Geometry::Point2d& nearest) const = 0;

   // Project
   virtual WBFL::Geometry::Point2d PointOnLineByPoints(const WBFL::Geometry::Point2d& point,const WBFL::Geometry::Point2d& start,const WBFL::Geometry::Point2d& end,Float64 offset) const = 0;
   virtual WBFL::Geometry::Point2d PointOnLineSegment(const WBFL::Geometry::Point2d& point,const WBFL::Geometry::LineSegment2d& segment,Float64 offset) const = 0;

   // Divide
   virtual std::vector<WBFL::Geometry::Point2d> Arc(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& vertex,const WBFL::Geometry::Point2d& to,IndexType nParts) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> BetweenPoints(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to,IndexType nParts) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> LineSegment(const WBFL::Geometry::LineSegment2d& segment,IndexType nParts) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> CompoundCurve(const WBFL::COGO::CompoundCurve& curve,IndexType nParts) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> Path(const WBFL::COGO::Path& path,IndexType nParts,Float64 start,Float64 end) const = 0;

   // Tangent
   virtual std::pair<WBFL::Geometry::Point2d,WBFL::Geometry::Point2d> External(const WBFL::Geometry::Point2d& center1,Float64 radius1,const WBFL::Geometry::Point2d& center2,Float64 radius2,WBFL::COGO::TangentSign sign) const = 0;
   virtual std::pair<WBFL::Geometry::Point2d,WBFL::Geometry::Point2d> Cross(const WBFL::Geometry::Point2d& center1,Float64 radius1,const WBFL::Geometry::Point2d& center2,Float64 radius2,WBFL::COGO::TangentSign sign) const = 0;
   virtual WBFL::Geometry::Point2d Point(const WBFL::Geometry::Point2d& center,Float64 radius,const WBFL::Geometry::Point2d& point,WBFL::COGO::TangentSign sign) const = 0;
};

#endif // INCLUDED_IFACE_ALIGNMENT_H_