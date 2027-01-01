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
#include <vector>
#include <functional>
#include <optional>
#include <utility>
#include <Math\Math.h>

#include <PGSuperTypes.h>
#include <Details.h>

#include <WBFLTools.h>
#include <GeomModel/GeomModel.h>
#include <CoordGeom/CoordGeom.h>

#include <PsgLib\LongRebarInstance.h>
#include <PsgLib\CastDeckActivity.h>
#include <GenericBridgeModel/GirderSection.h>
#include <GenericBridgeModel/RebarLayout.h>
#include <GeomModel/ElasticProperties.h>
#include <GeomModel/Section.h>
#include <GeomModel/ShapeProperties.h>
//#include <IFace\PointOfInterest.h>

///////////////////////////////////////////////////////////////////////////////
// NOTES:
// Slab Overhang = Distance from exterior girder to edge of slab
// Slab Edge Offset = Distance from Alignment to edge of slab
// Slab Offset = "A" Dimension

// PROJECT INCLUDES
//

// LOCAL INCLUDES
//

// FORWARD DECLARATIONS
//
class pgsPointOfInterest;
namespace WBFL::Reporter { class Chapter; }
class CPrecastSegmentData;
class CSplicedGirderData;
class CStrandData;
class CStrandRow;
class CPTData;
class CDuctData;
class CSegmentPTData;
class CSegmentDuctData;
class CPierData2;

interface IRCBeam2Ex;
class IEAFDisplayUnits;


class ISegmentLiftingDesignPointsOfInterest;
class ISegmentHaulingDesignPointsOfInterest;

namespace WBFL
{
   namespace Stability
   {
      class Girder;
      class LiftingStabilityProblem;
      class HaulingStabilityProblem;
   };

   namespace Materials
   {
      class ConcreteBase;
      class PsStrand;
      class Rebar;
   };
}

// MISCELLANEOUS
//

// constants for GetSegmentVolumeAndSurfaceArea
#define EXCLUDE_INTERIOR_SURFACE_AREA          0 // surface area of exterior of segment only
#define INCLUDE_INTERIOR_SURFACE_AREA          1 // surface area of exterior of segment plus surface area of voids
#define INCLUDE_HALF_INTERIOR_SURFACE_AREA     2 // surface area of exterior of segment plus half the surface area of voids (LRFD 5.4.2.3.2)

struct IntermediateDiaphragm
{
   IntermediateDiaphragm() :
   m_bCompute(false),P(0),H(0),T(0),W(0),Location(0)
   {
   }
   bool m_bCompute; // if true, computed based on H, T, and W, other use P
   Float64 P; // weight
   Float64 H; // height
   Float64 T; // thickness
   Float64 W; // width
   Float64 Location; // measured from left end of segment if precast or left end of span if cast-in-place
   bool operator<(const IntermediateDiaphragm& other) const { return Location < other.Location; }
};

struct SpaceBetweenGirder
{
   SpaceBetweenGirder() : firstGdrIdx(INVALID_INDEX),lastGdrIdx(INVALID_INDEX),spacing(0)
   {
   }
   GirderIndexType firstGdrIdx, lastGdrIdx;
   Float64 spacing;
};

struct BearingElevationDetails
{
   CGirderKey GirderKey;
   pgsTypes::PierFaceType PierFace;
   IndexType BearingIdx; // Can be more than one bearing for girder
   Float64 Station; // station where the elevations are computed
   Float64 Offset; // offset where the elevations are computed
   Float64 DesignGradeElevation; // Design (target) roadway elevation at Station and Offset (top of overlay if overlay built with bridge, top of deck for no overlay or future overlay)
   Float64 FinishedGradeElevation; // Computed roadway elevation at bearing. For "A" dim input this is always same as the design elevation. For spliced girders this may vary from design
   Float64 OverlayDepth; // depth of overlay (future overlays not considered)
   Float64 GrossSlabDepth;
   Float64 HaunchDepth;
   Float64 SlabOffset;
   Float64 Hg; // adjusted for girder orientation
   Float64 BrgRecess;
   Float64 BrgHeight;
   Float64 SolePlateHeight;
   Float64 TopBrgElevation;  // elevation at top of bearing
   Float64 BrgSeatElevation; // elevation at bottom of bearing
   Float64 ProfileGrade; // profile grade at CL Bearing
   Float64 CrossSlope; // Cross slope taken at work point
   Float64 BasicGirderGrade; // basic slope of girder (straight line between supports, includes temporary support elevation adjustments)
   Float64 PrecamberSlope; // rotation due to precamber
   Float64 GirderGrade; // slope of the girder with precamber rotation applied
   Float64 GirderOrientation; // lateral tilt angle if superelevation and girder follows
   Float64 BearingDeduct; // TxDOT Specific value
};

struct InterfaceShearWidthDetails
{
   Float64 wMating{0.0}; // total mating surface width
   Float64 wPanel{ 0.0 }; // reduction for precast panel support width
   Float64 wReduction{ 0.0 }; // general interface width reduction (from girder library entry)
   Float64 bvi{ 0.0 }; // interface shear width
   MatingSurfaceIndexType nMatingSurfaces{ 0 };
};

// Points on the line of a pier or a temporary support
struct PierPoints
{
   WBFL::Geometry::Point2d Left;      // intersection with the left edge of deck
   WBFL::Geometry::Point2d Alignment; // intersection with the alignment
   WBFL::Geometry::Point2d Bridge;    // intersection with the bridge line
   WBFL::Geometry::Point2d Right;     // intersection with the right edge of deck
};

// Points on the centerline of a segment
struct SegmentEndPoints
{
   WBFL::Geometry::Point2d Pier1; // intersection with the support line at the start of the segment
   WBFL::Geometry::Point2d End1;  // start of the segment
   WBFL::Geometry::Point2d Brg1;  // intersection with the bearing line at the start of the segment
   WBFL::Geometry::Point2d Brg2;  // intersection with the bearing line at the end of the segment
   WBFL::Geometry::Point2d End2;  // end of the segment
   WBFL::Geometry::Point2d Pier2; // intersection with the support line at the end of the segment
};

// Points at the ends of a segment that define its outline in plan. Left and right are looking ahead on station.
struct SegmentPlanPoints
{
   WBFL::Geometry::Point2d End1Left;
   WBFL::Geometry::Point2d End1;
   WBFL::Geometry::Point2d End1Right;
   WBFL::Geometry::Point2d End2Right;
   WBFL::Geometry::Point2d End2;
   WBFL::Geometry::Point2d End2Left;
};

struct DeckOverhangDetails
{
   Float64 Overhang{ 0.0 };             // horizontal distance from CL of the exterior web of the exterior girder to the edge of deck
   Float64 OverhangFromCLGirder{ 0.0 }; // horizontal distance from the CL girder to the edge of deck
   Float64 WebOffset{ 0.0 };            // horizontal distance from the CL girder to the CL of the exterior web,
                                        // measured along the same line as the overhang
   Float64 WebThickness{ 0.0 };         // thickness of the exterior web, measured along the same line
                                        // as the overhang
   bool bExists{ true };                // false when Overhang <= WebThickness/2, that is, when the edge of deck
                                        // does not reach past the exterior face of the exterior web
   WBFL::Geometry::Point2d pntDeckEdge;       // point where the measurement line intersects the edge of deck
   pgsPointOfInterest Poi;              // point of interest on the exterior girder where the overhang was measured
};

/*****************************************************************************
INTERFACE
   IBridge

   Interface to get information about the bridge.

DESCRIPTION
   Interface to get information about the bridge.
*****************************************************************************/
// {3BB24886-677B-11d2-883A-006097C68A9C}
DEFINE_GUID(IID_IBridge, 
0x3bb24886, 0x677b, 0x11d2, 0x88, 0x3a, 0x0, 0x60, 0x97, 0xc6, 0x8a, 0x9c);
class IBridge
{
public:
   ///////////////////////////////////////////////////
   // General Bridge Information
   ///////////////////////////////////////////////////

   // Returns true if the specified girder implements the IAsymmetric interface
   virtual bool IsAsymmetricGirder(const CGirderKey& girderKey) const = 0;

   // Returns true if bridge contains any girders with an asymmetric cross section
   virtual bool HasAsymmetricGirders() const = 0;

   // Returns true if bridge contains any girders with asymmetric prestressing (strands that aren't centered on the section).
   // Strand ecc.X() and the stress points at the corners of the girder are only used when HasAsymmetricGirders() or
   // HasAsymmetricPrestressing() is true.
   virtual bool HasAsymmetricPrestressing() const = 0;

   // Returns true if the bridge has girders that are not installed plumb
   virtual bool HasTiltedGirders() const = 0;

   // Returns the overall length of the bridge measured along the alignment between the first and last pier
   virtual Float64 GetLength() const = 0;

   // Returns the span length between piers measured along the alignment
   virtual Float64 GetSpanLength(SpanIndexType spanIdx) const = 0;

   // Returns the offset from the alignment to the bridge line
   virtual Float64 GetAlignmentOffset() const = 0;

   // Returns number of spans
   virtual SpanIndexType GetSpanCount() const = 0;

   // Returns number of permanent piers
   virtual PierIndexType GetPierCount() const = 0;

   // Returns number of temporary supports
   virtual SupportIndexType GetTemporarySupportCount() const = 0;

   // Returns number of girder groups
   virtual GroupIndexType GetGirderGroupCount() const = 0;

   // Returns number of girders in a girder group
   virtual GirderIndexType GetGirderCount(GroupIndexType grpIdx) const = 0;

   // Returns the number of girder lines in the bridge model
   // The number of girder lines is equal to the greatest number of
   // girders in each of the girder groups
   virtual GirderIndexType GetGirderlineCount() const = 0;

   // Returns the number of girders in a span
   virtual GirderIndexType GetGirderCountBySpan(SpanIndexType spanIdx) const = 0;

   // Returns the index of the pier at the start of a group
   virtual PierIndexType GetGirderGroupStartPier(GroupIndexType grpIdx) const = 0;

   // Returns the index of the pier at the end of a group
   virtual PierIndexType GetGirderGroupEndPier(GroupIndexType grpIdx) const = 0;

   // Returns the pier indices at the boundary of a group
   virtual void GetGirderGroupPiers(GroupIndexType grpIdx,PierIndexType* pStartPierIdx,PierIndexType* pEndPierIdx) const = 0;

   // Returns the index of the span at the start of a group
   virtual SpanIndexType GetGirderGroupStartSpan(GroupIndexType grpIdx) const = 0;

   // Returns the index of the span at the end of a group
   virtual SpanIndexType GetGirderGroupEndSpan(GroupIndexType grpIdx) const = 0;

   // Returns the spans indices at the boundary of a group
   virtual void GetGirderGroupSpans(GroupIndexType grpIdx,SpanIndexType* pStartSpanIdx,SpanIndexType* pEndSpanIdx) const = 0;

   // Returns the girder group index that a span is part of
   virtual GroupIndexType GetGirderGroupIndex(SpanIndexType spanIdx) const = 0;

   // Returns the indices of the girder groups on either side of a pier (could be the same girder group)
   virtual void GetGirderGroupIndex(PierIndexType pierIdx,GroupIndexType* pBackGroupIdx,GroupIndexType* pAheadGroupIdx) const = 0;

   // Returns the span length for the specified girder in the specified span
   // measured along the CL girder. The span length is measured between the CL Piers except at
   // group boundaries where a hinge or roller boundary condition is used, in which case the
   // span length is measured from/to the CL-Brg.
   virtual Float64 GetSpanLength(SpanIndexType spanIdx,GirderIndexType gdrIdx) const = 0;
   virtual Float64 GetSpanLength(const CSpanKey& spanKey) const = 0;

   // Returns the span length for the specified girder in the specified span
   // measured along the CL girder. The span length is measured between the CL Piers except
   // at the first and last pier in the bridge, in which case the span length is measured
   // from/to the CL-Bearing.
   virtual Float64 GetFullSpanLength(const CSpanKey& spanKey) const = 0;

   // returns the length of a girder line
   virtual Float64 GetGirderlineLength(GirderIndexType gdrLineIdx) const = 0;

   // returns the layout length of a girder
   virtual Float64 GetGirderLayoutLength(const CGirderKey& girderKey) const = 0;

   // returns the length of the girder measured along the centerline of its segments between the CL-Bearing
   // at the end piers
   virtual Float64 GetGirderSpanLength(const CGirderKey& girderKey) const = 0;

   // returns the end to end length of the girder measured along the centerline of its segments
   virtual Float64 GetGirderLength(const CGirderKey& girderKey) const = 0;

   // Returns the girder that is in a girder line in one girder group, or in one span. This is the one rule for which girder that is,
   // and the GetGirderline functions use it. Never work out the index of a girder in another group with Min(gdrIdx,nGirders-1):
   // the groups can have different numbers of girders, and the rule may change.
   // Currently, a group with fewer girders than the line needs has its last girder in the line.
   virtual CGirderKey GetGirderInLine(GirderIndexType gdrLineIdx, GroupIndexType grpIdx) const = 0;
   virtual CSpanKey GetSpanInLine(GirderIndexType gdrLineIdx, SpanIndexType spanIdx) const = 0;

   // fills vGirderKeys with the girder keys that make up a girder line (does not empty the container)
   virtual void GetGirderline(GirderIndexType gdrLineIdx, std::vector<CGirderKey>* pvGirderKeys) const = 0;

   // fills vGirderKeys with the girder keys that make up a girder line between start and end group
   virtual void GetGirderline(GirderIndexType gdrLineIdx, GroupIndexType startGroupIdx, GroupIndexType endGroupIdx,std::vector<CGirderKey>* pvGirderKeys) const = 0;

   // fills the vector with girder keys that make up the girder line described by girderKey. If girderKey.groupIndex == ALL_GROUPS
   // all groups are used, otherwise the specified group is used.
   virtual void GetGirderline(const CGirderKey& girderKey, std::vector<CGirderKey>* pvGirderKeys) const = 0;

   // returns the cantilever length of a girder. If the girder end is not cantilevered, returns 0.
   virtual Float64 GetCantileverLength(SpanIndexType spanIdx,GirderIndexType gdrIdx,pgsTypes::MemberEndType endType) const = 0;
   virtual Float64 GetCantileverLength(const CSpanKey& spanKey,pgsTypes::MemberEndType endType) const = 0;

   ///////////////////////////////////////////////////
   // Segment geometry
   ///////////////////////////////////////////////////

   // Returns a vector of segment index/length pairs for the length of each segment in a span for a given girder.
   // The first item in the pair is the segment index and the second item is the length of the segment
   // within the given span. Segment lengths are measured between CL-Piers and CL-Temporary Supports except for the
   // first segment in the first group and last segment in the last group where the start and end of the segments 
   // are measured from the CL-Bearing.
   virtual std::vector<std::pair<SegmentIndexType,Float64>> GetSegmentLengths(const CSpanKey& spanKey) const = 0;

   // Returns the number of segments in a girder
   virtual SegmentIndexType GetSegmentCount(const CGirderKey& girderKey) const = 0;
   virtual SegmentIndexType GetSegmentCount(GroupIndexType grpIdx,GirderIndexType gdrIdx) const = 0;

   // End-to-end length of segment
   virtual Float64 GetSegmentLength(const CSegmentKey& segmentKey) const = 0;

   // CL Brg to CL Brg span length (measured between CL Brg of temporary supports if used)
   virtual Float64 GetSegmentSpanLength(const CSegmentKey& segmentKey) const = 0;

   // CL Pier - CL Pier length of the segment centerline
   virtual Float64 GetSegmentLayoutLength(const CSegmentKey& segmentKey) const = 0;

   // Returns the layout length of the segment, except for the first and last
   // segment in a group. For the first and last segment of the group,
   // the length is measured to the start/end face of the segment
   virtual Float64 GetSegmentFramingLength(const CSegmentKey& segmentKey) const = 0;

   // Distance from end of girder to C.L. bearing - along girder
   virtual Float64 GetSegmentStartEndDistance(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentEndEndDistance(const CSegmentKey& segmentKey) const = 0;
   
   // Distance from C.L. pier to C.L. brg - along girder
   virtual Float64 GetSegmentStartBearingOffset(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentEndBearingOffset(const CSegmentKey& segmentKey) const = 0;

   // Length of the bearing support at the start and end of the segment. This is the length of the bearing support along the girder centerline.
   virtual Float64 GetSegmentStartSupportLength(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentEndSupportLength(const CSegmentKey& segmentKey) const = 0;

   // End-to-end length of segment, measured along the grade 
   virtual Float64 GetSegmentPlanLength(const CSegmentKey& segmentKey) const = 0;

   // Segment cantilevers are to be modeled if the cantilever length is
   // at least the depth of the non-composite member. This method
   // provides a uniform means of determining if cantilevers are to be modeled
   virtual void ModelCantilevers(const CSegmentKey& segmentKey,bool* pbLeftCantilever,bool* pbRightCantilever) const = 0;
   virtual void ModelCantilevers(const CSegmentKey& segmentKey, Float64 leftSupportDistance, Float64 rightSupportDistance,bool* pbLeftCantilever, bool* pbRightCantilever) const = 0;

   // Grade of segment
   virtual Float64 GetSegmentSlope(const CSegmentKey& segmentKey) const = 0;

   // Slab Offset
   virtual Float64 GetSlabOffset(const CSegmentKey& segmentKey,pgsTypes::MemberEndType end) const = 0;
   virtual void GetSlabOffset(const CSegmentKey& segmentKey, Float64* pStart, Float64* pEnd) const = 0;

   // Adjustments from temporary support elevation adjustments
   virtual Float64 GetElevationAdjustment(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetRotationAdjustment(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0;

   // Distance from CLPier to CL Bearing, measured along CL of segment
   virtual Float64 GetCLPierToCLBearingDistance(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,pgsTypes::MeasurementType measure) const = 0;
   virtual Float64 GetCLPierToSegmentEndDistance(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,pgsTypes::MeasurementType measure) const = 0;

   // Returns the direction of a segment
   virtual WBFL::COGO::Direction GetSegmentBearing(const CSegmentKey& segmentKey) const = 0;

   // Returns the direction of a segment normal
   virtual WBFL::COGO::Direction GetSegmentNormal(const CSegmentKey& segmentKey) const = 0;

   // Returns the angle between a segment and the CL of its supporting element (pier or temporary support)
   virtual WBFL::COGO::Angle GetSegmentAngle(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType) const = 0;

   // Returns the angle between the plane of the end face of a segment and its centerline
   virtual WBFL::COGO::Angle GetSegmentSkewAngle(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType) const = 0;

   // Returns the key for the segment that crosses the pier
   virtual CSegmentKey GetSegmentAtPier(PierIndexType pierIdx,const CGirderKey& girderKey) const = 0;

   // Gets the segments on either side of the specified pier. If there isn't a segment, the segment index part of the segment key will be INVALID_INDEX
   virtual void GetSegmentsAtPier(PierIndexType pierIdx, GirderIndexType gdrIdx, CSegmentKey* pBackSegmentKey, CSegmentKey* pAheadSegmentKey) const = 0;

   // Gets the span indices for the spans the segment starts and ends in
   virtual void GetSpansForSegment(const CSegmentKey& segmentKey,SpanIndexType* pStartSpanIdx,SpanIndexType* pEndSpanIdx) const = 0;

   // Returns normal distance from the alignment, at the given station, to the CL-Segment line (extended) 
   virtual Float64 GetSegmentOffset(const CSegmentKey& segmentKey,Float64 station) const = 0;

   // Returns a point on a segment, located at Xpoi from the start of the segment
   virtual WBFL::Geometry::Point2d GetPoint(const CSegmentKey& segmentKey,Float64 Xpoi,pgsTypes::PlanCoordinateType pcType) const = 0;

   // Returns a point on a segment at a point of interest
   virtual WBFL::Geometry::Point2d GetPoint(const pgsPointOfInterest& poi,pgsTypes::PlanCoordinateType pcType) const = 0;

   // Returns station and offset for a point on a segment
   virtual void GetStationAndOffset(const CSegmentKey& segmentKey,Float64 Xpoi,Float64* pStation,Float64* pOffset) const = 0;

   // Returns station and offset for a point on a segment
   virtual void GetStationAndOffset(const pgsPointOfInterest& poi,Float64* pStation,Float64* pOffset) const = 0;

   // Computes the intersection point of a segment and a pier. Returns true if the intersection is found
   virtual std::optional<WBFL::Geometry::Point2d> GetSegmentPierIntersection(const CSegmentKey& segmentKey,PierIndexType pierIdx,pgsTypes::PlanCoordinateType pcType) const = 0;

   // Computes the intersection point of a segment and a temporary support. Returns true if the intersection is found
   virtual std::optional<WBFL::Geometry::Point2d> GetSegmentTempSupportIntersection(const CSegmentKey& segmentKey,SupportIndexType tsIdx,pgsTypes::PlanCoordinateType pcType) const = 0;

   // Returns true if the girder is in an interior girder
   virtual bool IsInteriorGirder(const CGirderKey& girderKey) const = 0;

   // Returns true if the girder is in an exterior girder
   virtual bool IsExteriorGirder(const CGirderKey& girderKey) const = 0;

   // Returns true if the girder is in the left exterior girder
   virtual bool IsLeftExteriorGirder(const CGirderKey& girderKey) const = 0;

   // Returns true if the girder is in the right exterior girder
   virtual bool IsRightExteriorGirder(const CGirderKey& girderKey) const = 0;

   // Returns true if the girder is in an obtuse corner of the bridge, in plan view.
   // Determination of obtuse corner is for computing the shear correction factor for skew.
   // Only the exterior and first interior girders can be in an obtuse corner.
   virtual bool IsObtuseCorner(const CSpanKey& spanKey,pgsTypes::MemberEndType endType) const = 0;

   // Returns true if the girder segment has a roughened surface
   virtual bool AreGirderTopFlangesRoughened(const CSegmentKey& segmentKey) const = 0;

   // Gets the span index for a given station. There is no span if the station is before or after the bridge
   [[nodiscard]] virtual std::optional<SpanIndexType> GetSpan(Float64 station) const = 0;

   // clear distance between girders. If poi is on an exterior girder, the left/right parameter will
   // be zero
   virtual void GetDistanceBetweenGirders(const pgsPointOfInterest& poi,Float64 *pLeft,Float64* pRight) const = 0;

   // clear distance between the bottom flanges of the girder. If poi is on an exterior girder, the
   // left/right parameter will be < 0 (meaning not applicable)
   virtual void GetBottomFlangeClearance(const pgsPointOfInterest& poi,Float64* pLeft,Float64* pRight) const = 0;

   ////// NOTE: All spacings below are between top CL of girder unless otherwise specified /////
   // returns the spacing between girders. adjacent spaces that are the same are grouped together
   // the returned vector is empty if the spacings could not be determined (e.g. station is off the bridge)
   virtual std::vector<SpaceBetweenGirder> GetGirderSpacing(Float64 station) const = 0;

   virtual std::vector<Float64> GetGirderSpacing(SpanIndexType spanIdx,Float64 Xspan) const = 0;

   // returns girder spacing at a pier. The vector will contain nGirders-1 spaces
   virtual std::vector<Float64> GetGirderSpacing(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace, pgsTypes::MeasurementLocation measureLocation, pgsTypes::MeasurementType measureType) const = 0;

   // returns girder spacing at a temporary support. The vector will contain nGirders-1 spaces
   virtual std::vector<Float64> GetGirderSpacingAtTemporarySupport(SupportIndexType tsIdx, pgsTypes::PierFaceType pierFace, pgsTypes::MeasurementLocation measureLocation, pgsTypes::MeasurementType measureType) const = 0;

   // Same as GetGirderSpacing(fl64) above, except returns spacings at bottom CL girder
   virtual std::vector<SpaceBetweenGirder> GetGirderSpacingAtBottomClGirder(Float64 station) const = 0;

   // Returns the offset from the offset measure datum to the specified girder, measured along the CL pier
   virtual Float64 GetGirderOffset(GirderIndexType gdrIdx,PierIndexType pierIdx,pgsTypes::PierFaceType pierFace,pgsTypes::OffsetMeasurementType offsetMeasureDatum) const = 0;

   // Returns the left and right girder spacing for a point along a girder. If the girder is an exterior girder
   // the slab overhang is returned on the exterior side of the girder. The spacing is measured normal to the girder
   virtual void GetSpacingAlongGirder(const CGirderKey& girderKey,Float64 Xg,Float64* leftSpacing,Float64* rightSpacing) const = 0;
   virtual void GetSpacingAlongGirder(const pgsPointOfInterest& poi,Float64* leftSpacing,Float64* rightSpacing) const = 0;

   // Returns the configuration data for a segment (material properties, strands, etc)
   virtual GDRCONFIG GetSegmentConfiguration(const CSegmentKey& segmentKey) const = 0;

   virtual void ResolveSegmentVariation(const CPrecastSegmentData* pSegment, std::array<Float64, 4>& Xhp) const = 0;

   ///////////////////////////////////////////////////
   // Closure Joints
   ///////////////////////////////////////////////////

   // Returns the length of the specified closure joint
   virtual Float64 GetClosureJointLength(const CClosureKey& closureKey) const = 0;

   // Returns the left and right size of the closure joint.
   virtual void GetClosureJointSize(const CClosureKey& closureKey,Float64* pLeft,Float64* pRight) const = 0;

   // Returns the angle between segments that are joined at this closure joint
   virtual WBFL::COGO::Angle GetAngleBetweenSegments(const CClosureKey& closureKey) const = 0;

   ///////////////////////////////////////////////////
   // Diaphragms
   ///////////////////////////////////////////////////

   virtual void GetPierDiaphragmSize(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace,Float64* pW,Float64* pH) const = 0;
   virtual void GetPierDiaphragmSize(const CPierData2& pierData,pgsTypes::PierFaceType pierFace,Float64* pW,Float64* pH) const = 0;
   // return true if weight of diaphragm is carried by girder
   virtual bool DoesPierDiaphragmLoadGirder(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace) const = 0;
   // Get location of end diaphragm load (c.g.) measured from c.l. bearing along girder
   // Only applicable if DoesPierDiaphragmLoadGirder returns true
   virtual Float64 GetPierDiaphragmLoadLocation(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType) const = 0;
   
   // Returns a vector of intermediate diaphragm loads for diaphragms that are precast with the
   // girder.
   virtual std::vector<IntermediateDiaphragm> GetPrecastDiaphragms(const CSegmentKey& segmentKey) const = 0;

   // Returns a vector of intermediate diaphragm loads for diaphragms that are cast at the bridge site.
   virtual std::vector<IntermediateDiaphragm> GetCastInPlaceDiaphragms(const CSpanKey& spanKey) const = 0;

   ///////////////////////////////////////////////////
   // Slab data
   ///////////////////////////////////////////////////

   virtual pgsTypes::SupportedDeckType GetDeckType() const = 0;
   virtual pgsTypes::WearingSurfaceType GetWearingSurfaceType() const = 0;
   virtual bool IsCompositeDeck() const = 0;
   virtual bool HasOverlay() const = 0;
   virtual bool IsFutureOverlay() const = 0;
   virtual Float64 GetOverlayWeight() const = 0;
   virtual Float64 GetOverlayDepth(IntervalIndexType interval) const = 0; // will return 0.0 if before overlay application interval
   virtual Float64 GetSacrificalDepth() const = 0;
   virtual Float64 GetFillet() const = 0;
   virtual Float64 GetAssumedExcessCamber(SpanIndexType spanIdx,GirderIndexType gdr) const = 0;
   virtual Float64 GetGrossSlabDepth(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetStructuralSlabDepth(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetCastSlabDepth(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetPanelDepth(const pgsPointOfInterest& poi) const = 0;
   virtual pgsTypes::HaunchInputDepthType GetHaunchInputDepthType() const = 0;


   // Returns distance from the left exterior girder to the edge of slab, measured normal to the alignment
   // Xb is measured in Bridge Line Coordinates and can be easily determined by station
   // at the section where the overhang is desired and the station of pier 0
   virtual Float64 GetLeftSlabOverhang(Float64 Xb) const = 0;
   // distFromStartOfSpan is measured along the alignment and can be easily determined by station
   // at the section where the overhang is desired and the station of the pier at the start of the span
   virtual Float64 GetLeftSlabOverhang(SpanIndexType spanIdx,Float64 distFromStartOfSpan) const = 0;

   // Returns distance from the right exterior girder to the edge of slab, measured normal to the alignment
   // Xb is measured in Bridge Line Coordinates and can be easily determined by station
   // at the section where the overhang is desired and the station of pier 0
   virtual Float64 GetRightSlabOverhang(Float64 Xb) const = 0;
   // distFromStartOfSpan is measured along the alignment and can be easily determined by station
   // at the section where the overhang is desired and the station of the pier at the start of the span
   virtual Float64 GetRightSlabOverhang(SpanIndexType spanIdx,Float64 distFromStartOfSpan) const = 0;

   // Returns the deck overhang at poi, measured to the side indicated, along a line that is
   // normal to the alignment or normal to the CL girder. The overhang is measured from the CL
   // of the exterior web of the exterior girder. For sections with a single web, the CL of the
   // beam is the reference. poi must be on the exterior girder for the side indicated.
   virtual DeckOverhangDetails GetDeckOverhangDetails(const pgsPointOfInterest& poi,pgsTypes::SideType side,pgsTypes::DeckOverhangMeasurementType measure) const = 0;

   // Returns false when the bridge does not have a deck overhang. This is the case when there
   // is no deck and the exterior girders are solid sections (e.g., slab beams)
   virtual bool HasDeckOverhang() const = 0;

   // Returns distance from the alignment to the left slab edge, measured normal to the alignment
   // Xb is measured in Bridge Line Coordinates and can be easily determined by station
   // at the section where the end offset is desired and the station of pier 0
   virtual Float64 GetLeftSlabEdgeOffset(Float64 Xb) const = 0;
   // returns the edge offset at the location where the CL Pier intersects the alignment
   virtual Float64 GetLeftSlabEdgeOffset(PierIndexType pierIdx) const = 0;

   // Returns distance from the alignment to the right slab edge, measured normal to the alignment
   // Xb is measured in Bridge Line Coordinates and can be easily determined by station
   // at the section where the end offset is desired and the station of pier 0
   virtual Float64 GetRightSlabEdgeOffset(Float64 Xb) const = 0;
   // returns the edge offset at the location where the CL Pier intersects the alignment
   virtual Float64 GetRightSlabEdgeOffset(PierIndexType pierIdx) const = 0;

   // Returns the curb-to-curb width of the deck measured normal to the alignment along a line
   // passing through the POI
   virtual Float64 GetCurbToCurbWidth(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetCurbToCurbWidth(const CSegmentKey& segmentKey,Float64 distFromStartOfSpan) const = 0;
   // Returns the curb-to-curb width of the deck measured at Xb.
   // Xb is in Bridge Line Coordinates can be easily determined by station at the section where the end offset is
   // desired and the station of pier 0
   virtual Float64 GetCurbToCurbWidth(Float64 Xb) const = 0;
   // Returns the offset from the alignment to the left curb line measured at Xb.
   // Xb is measured in Bridge Line Coordinates and can be easily determined by station at the section where the end offset is
   // desired and the station of pier 0
   virtual Float64 GetLeftCurbOffset(Float64 Xb) const = 0;
   // Returns the offset from the alignment to the right curb line measured at Xb.
   // Xb is measured in Bridge Line Coordinates and can be easily determined by station at the section where the end offset is
   // desired and the station of pier 0
   virtual Float64 GetRightCurbOffset(Float64 Xb) const = 0;
   // Returns the offset from the alignment to the left curb line measured at distFromStartOfSpan along the alignment.
   // distFromStartOfSpan can be easily determined by station at the section where the offset is
   // desired and the station of the pier at the start of the span.
   virtual Float64 GetLeftCurbOffset(SpanIndexType spanIdx,Float64 distFromStartOfSpan) const = 0;
   // Returns the offset from the alignment to the right curb line measured at distFromStartOfSpan along the alignment.
   // distFromStartOfSpan can be easily determined by station at the section where the offset is
   // desired and the station of the pier at the start of the span.
   virtual Float64 GetRightCurbOffset(SpanIndexType spanIdx,Float64 distFromStartOfSpan) const = 0;
   // Returns the offset from the alignment to the left curb line along a line normal to the alignment
   // passing through the point where the CL pier line intersects the alignment
   virtual Float64 GetLeftCurbOffset(PierIndexType pierIdx) const = 0;
   // Returns the offset from the alignment to the right curb line along a line normal to the alignment
   // passing through the point where the CL pier line intersects the alignment
   virtual Float64 GetRightCurbOffset(PierIndexType pierIdx) const = 0;

   // Offset distances to curb line of interior barrier or sidewalk curb if present
   // Xb is in Bridge Line Coordinates
   virtual Float64 GetLeftInteriorCurbOffset(Float64 Xb) const = 0;
   virtual Float64 GetRightInteriorCurbOffset(Float64 Xb) const = 0;
   virtual Float64 GetLeftInteriorCurbOffset(PierIndexType pierIdx) const = 0;
   virtual Float64 GetRightInteriorCurbOffset(PierIndexType pierIdx) const = 0;
   virtual Float64 GetInteriorCurbToCurbWidth(Float64 Xb) const = 0;
   
   // this are the locations that the overlay butts up to
   virtual Float64 GetLeftOverlayToeOffset(Float64 Xb) const = 0;
   virtual Float64 GetRightOverlayToeOffset(Float64 Xb) const = 0;
   virtual Float64 GetLeftOverlayToeOffset(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetRightOverlayToeOffset(const pgsPointOfInterest& poi) const = 0;

   virtual std::vector<WBFL::Geometry::Point2d> GetSlabPerimeter(IndexType nPoints,pgsTypes::PlanCoordinateType pcType) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetSlabPerimeter(SpanIndexType startSpanIdx,SpanIndexType endSpanIdx,IndexType nPoints,pgsTypes::PlanCoordinateType pcType) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetSlabPerimeter(PierIndexType startPierIdx, Float64 Xstart, PierIndexType endPierIdx, Float64 Xend, IndexType nPoints, pgsTypes::PlanCoordinateType pcType) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetSpanPerimeter(SpanIndexType spanIdx,IndexType nPoints,pgsTypes::PlanCoordinateType pcType) const = 0;

   virtual WBFL::Geometry::Point2d GetLeftSlabEdgePoint(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const = 0;
   virtual WBFL::Geometry::Point3d GetLeftSlabEdgePoint3d(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const = 0;
   virtual WBFL::Geometry::Point2d GetRightSlabEdgePoint(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const = 0;
   virtual WBFL::Geometry::Point3d GetRightSlabEdgePoint3d(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const = 0;

   virtual WBFL::Geometry::Point2d GetLeftCurbLinePoint(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const = 0;
   virtual WBFL::Geometry::Point3d GetLeftCurbLinePoint3d(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const = 0;
   virtual WBFL::Geometry::Point2d GetRightCurbLinePoint(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const = 0;
   virtual WBFL::Geometry::Point3d GetRightCurbLinePoint3d(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const = 0;

   // Distance from Roadway surface to girder top chord. This is adjusted for temp support elevation adjustments, if applicable.
   virtual Float64 GetRoadwayToTopGirderChordDistance(const pgsPointOfInterest& poi) const = 0;

   // Distance from top of slab of girder top chord line. Does not include temporary support elevation chord adjustment. 
   // Same as top of girder if no slab. Same as roadway if no overlay at time of GCE and no TS elevation adjustment.
   virtual Float64 GetTopSlabToTopGirderChordDistance(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetTopSlabToTopGirderChordDistance(const pgsPointOfInterest& poi, Float64 Astart, Float64 Aend) const = 0;
   
   // returns the number of deck casting regions
   virtual IndexType GetDeckCastingRegionCount() const = 0;

   // Gets the limits of a deck casting region. The boundary is defined by the first and last pier, along with an offset from those piers (positive values are up station)
   // The region's casting sequence number is returned as well. The provided cast deck activity is used. If, null, the deck casting activity from the current timeline is used
   virtual void GetDeckCastingRegionLimits(IndexType regionIdx, PierIndexType* pStartPierIdx, Float64* pXstart, PierIndexType* pEndPierIdx, Float64* pXend, CCastingRegion::RegionType* pRegionType, IndexType* pSequenceIdx,const CCastDeckActivity* pActivity=nullptr) const = 0;

   // Gets the perimeter of the deck casting region.
   // If startSpanIdx or endSpanIdx is specified, the perimeter of the region is constrained by the piers at the boundaries of this spans
   // To get the full region, use ALL_SPANS for startSpanIdx and endSpanIdx
   virtual std::vector<WBFL::Geometry::Point2d> GetDeckCastingRegionPerimeter(IndexType regionIdx, IndexType nPoints, pgsTypes::PlanCoordinateType pcType, CCastingRegion::RegionType* pRegionType, IndexType* pSequenceIdx, const CCastDeckActivity* pActivity) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetDeckCastingRegionPerimeter(IndexType regionIdx, SpanIndexType startSpanIdx, SpanIndexType endSpanIdx, IndexType nPoints, pgsTypes::PlanCoordinateType pcType, CCastingRegion::RegionType* pRegionType, IndexType* pSequenceIdx, const CCastDeckActivity* pActivity) const = 0;

   ///////////////////////////////////////////////////
   // Pier data
   ///////////////////////////////////////////////////

   virtual Float64 GetPierStation(PierIndexType pierIdx) const = 0;
   virtual Float64 GetBearingStation(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace) const = 0;
   virtual void GetWorkingPointLocation(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace,const CGirderKey& girderKey,Float64* pStation,Float64* pOffset) const = 0;
   virtual WBFL::COGO::Direction GetPierDirection(PierIndexType pierIdx) const = 0;
   virtual WBFL::COGO::Angle GetPierSkew(PierIndexType pierIdx) const = 0;
   virtual PierPoints GetPierPoints(PierIndexType pierIdx,pgsTypes::PlanCoordinateType pcType) const = 0;
   virtual void IsContinuousAtPier(PierIndexType pierIdx,bool* pbLeft,bool* pbRight) const = 0;
   virtual void IsIntegralAtPier(PierIndexType pierIdx,bool* pbLeft,bool* pbRight) const = 0;

   // Returns the connection boundary condition at a pier (only valid if IsBoundaryPier returns true)
   virtual pgsTypes::BoundaryConditionType GetBoundaryConditionType(PierIndexType pierIdx) const = 0;

   // Returns the segment connection type at a pier (only valid if IsInteriorPier returns true)
   virtual pgsTypes::PierSegmentConnectionType GetPierSegmentConnectionType(PierIndexType pierIdx) const = 0;

   virtual bool IsAbutment(PierIndexType pierIdx) const = 0; // returns true if pier is an end abutment
   virtual bool IsPier(PierIndexType pierIdx) const = 0; // returns true if pier is an intermediate pier

   virtual bool IsInteriorPier(PierIndexType pierIdx) const = 0; // returns true if the pier is interior to a girder group
   virtual bool IsBoundaryPier(PierIndexType pierIdx) const = 0; // returns true if the pier is at a boundary of a girder group

   // The names say what the location is in: a CSegmentKey is also a CGirderKey, so with one name the wrong function could be called.

   // Returns the distance from the start of the segment to the CL pier (segment coordinates). It is negative if the pier is before the start
   // of the segment. Empty if the pier line doesn't cross the line of the segment.
   virtual std::optional<Float64> GetPierLocationInSegment(PierIndexType pierIdx,const CSegmentKey& segmentKey) const = 0;

   // Returns the location of the CL pier in girder path coordinates. The pier must be a pier of the girder's group
   virtual Float64 GetPierLocationInGirder(PierIndexType pierIdx,const CGirderKey& girderKey) const = 0;

   // Converts an orientation at a station to a skew angle. The orientation is what a user enters: "Normal", a skew angle, or a bearing.
   // This is usually for piers that aren't in the bridge model yet. Empty if the string isn't an orientation.
   virtual std::optional<Float64> GetSkewAngle(Float64 station,LPCTSTR strOrientation) const = 0;

   // returns the type of model used to define a pier
   virtual pgsTypes::PierModelType GetPierModelType(PierIndexType pierIdx) const = 0;

   virtual Float64 GetDeckThickness() const = 0;
    // Returns the cross beam profile in Pier Coordinates
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetUpperXBeamProfile(PierIndexType pierIdx) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetUpperXBeamProfile(const CPierData2& pierData) const = 0;
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetLowerXBeamProfile(PierIndexType pierIdx) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetLowerXBeamProfile(const CPierData2& pierData) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetBottomXBeamProfile(const CPierData2& pierData) const = 0;
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetXBeamProfile(const CPierData2& pierData, pgsTypes::Stage stage) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetPierBottomSurface(const CPierData2& pierData) const = 0;
   virtual Float64 ConvertPierToCurbLineCoordinate(PierIndexType pierIdx, Float64 Xpier) const = 0;
   virtual Float64 ConvertPierToCurbLineCoordinate(const CPierData2& pierData, Float64 Xpier) const = 0;
   virtual Float64 GetElevation(PierIndexType pierIdx, Float64 Xcl) const = 0;
   virtual Float64 GetElevation(const CPierData2& pierData, Float64 Xcl) const = 0;
   virtual void CreateDeckProfileFunction(const CPierData2& pierData, WBFL::Math::PiecewiseFunction* pFN) const = 0;
   virtual Float64 GetMaxColumnHeight(PierIndexType pierIdx) const = 0;
   virtual Float64 ConvertPierToCrossBeamCoordinate(PierIndexType pierIdx, Float64 Xpier) const = 0;
   virtual Float64 ConvertCurbLineToPierCoordinate(const CPierData2& pierData, Float64 Xcl) const = 0;
   virtual Float64 ConvertCurbLineToCrossBeamCoordinate(const CPierData2& pierData, Float64 Xcl) const = 0;
   virtual Float64 ConvertPierToCrossBeamCoordinate(const CPierData2& pierData, Float64 Xpier) const = 0;
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetXBeamShape(PierIndexType pierIdx, pgsTypes::Stage stage, Float64 Xxb) const = 0;
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetXBeamShape(const CPierData2& pierData, pgsTypes::Stage stage, Float64 Xxb) const = 0;
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetUpperXBeamShape(const CPierData2& pierData, Float64 Xxb) const = 0;
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetLowerXBeamShape(const CPierData2& pierData, Float64 Xxb) const = 0;
   virtual void GetUpperXBeamDimensions(PierIndexType pierIdx, Float64* pd, Float64* pw) const = 0;
   virtual void GetUpperXBeamDimensions(const CPierData2& pierData, Float64* pd, Float64* pw) const = 0;
   virtual Float64 GetPierDepth(PierIndexType pierIdx, pgsTypes::Stage stage, Float64 xLoc) const = 0;
   virtual Float64 GetPierDepth(const CPierData2& pierData, pgsTypes::Stage stage, Float64 xLoc) const = 0;
   virtual pgsTypes::PierType GetPierType(PierIndexType pierIdx) const = 0;
   virtual pgsTypes::PierType GetPierType(const CPierData2& pierData) const = 0;

   // returns the number of columns at a pier.
   virtual ColumnIndexType GetColumnCount(PierIndexType pierIdx) const = 0;

   // returns the basic properties for a single column at a pier... all columns at a pier are assumed
   // to be the same. if bSkewAdjust is true, the column properties are adjusted for skew and the
   // moment of inertia about an axis normal to the alignment is returned
   virtual void GetColumnProperties(PierIndexType pierIdx,ColumnIndexType colIdx,bool bSkewAdjust,Float64* pHeight,Float64* pA,Float64* pI) const = 0;

   virtual Float64 GetColumnLocation(PierIndexType pierIdx, IndexType colIdx) const = 0;
   virtual Float64 GetColumnLocation(const CPierData2& pierData, IndexType colIdx) const = 0;
   virtual Float64 GetTopColumnElevation(PierIndexType pierIdx, IndexType colIdx) const = 0;
   virtual Float64 GetTopColumnElevation(const CPierData2& pierData, IndexType colIdx) const = 0;
   virtual Float64 GetBottomColumnElevation(const CPierData2& pierData, IndexType colIdx) const = 0;
   virtual Float64 GetDelta(const CPierData2& pierData) const = 0;
   virtual Float64 ConvertCrossBeamToPierCoordinate(PierIndexType pierIdx, Float64 Xxb) const = 0;
   virtual Float64 ConvertCrossBeamToPierCoordinate(const CPierData2& pierData, Float64 Xxb) const = 0;
   virtual Float64 ConvertCrossBeamToCurbLineCoordinate(const CPierData2& pierData, Float64 Xxb) const = 0;

   // negative moment calculations and results need not be processed if a simple span analysis is
   // used or if there isn't any continuity.
   // this method returns true when negative moments should be processed for a given span.
   // Use ALL_SPANS for to evaluate all spans
   virtual bool ProcessNegativeMoments(SpanIndexType spanIdx) const = 0;

   // Returns the span the temporary support is in, and the distance from the start of that span, measured along the girder.
   // Empty if the temporary support isn't in a span of this girder.
   virtual std::optional<std::pair<SpanIndexType,Float64>> GetTemporarySupportLocationInSpan(SupportIndexType tsIdx,const CGirderKey& girderKey) const = 0;

   // Returns the distance from the start of the segment to the CL temporary support (segment coordinates). It is negative if the
   // temporary support is before the start of the segment, such as in the closure joint before it.
   // Empty if the temporary support line doesn't cross the line of the segment.
   virtual std::optional<Float64> GetTemporarySupportLocationInSegment(SupportIndexType tsIdx,const CSegmentKey& segmentKey) const = 0;

   // Returns the location of the CL temporary support in girder path coordinates.
   // Empty if the temporary support isn't in a span of this girder.
   virtual std::optional<Float64> GetTemporarySupportLocationInGirder(SupportIndexType tsIdx,const CGirderKey& girderKey) const = 0;

   // returns the temporary support type (StrongBack or ErectionTower)
   virtual pgsTypes::TemporarySupportType GetTemporarySupportType(SupportIndexType tsIdx) const = 0;

   // returns the segment connection type at the temporary support
   virtual pgsTypes::TempSupportSegmentConnectionType GetSegmentConnectionTypeAtTemporarySupport(SupportIndexType tsIdx) const = 0;

   // gets the segment keys for the segments framing into the left and right side of a temporary support
   virtual void GetSegmentsAtTemporarySupport(GirderIndexType gdrIdx,SupportIndexType tsIdx,CSegmentKey* pLeftSegmentKey,CSegmentKey* pRightSegmentKey) const = 0;

   virtual WBFL::COGO::Direction GetTemporarySupportDirection(SupportIndexType tsIdx) const = 0;

   virtual Float64 GetTemporarySupportStation(SupportIndexType tsIdx) const = 0;

   // returns true if any of the temporary supports have non-zero elevation adjustments
   virtual bool HasTemporarySupportElevationAdjustments() const = 0;

   // Compute bearing elevation data for each girder along bearing line
   // Vector returned has special cases for results with BearingIndex values at CL girder and for single bearing locations. For multi
   // bearing cases an extra CL value is inserted at the start of each girder location. For single bearings, only one value is 
   // returned since it is by definition at the CL. All bearings along a bearing line can be requested by setting gdrIdx==ALL_GIRDERS
   // Elevation computation can be a pure geometry comp if bIgnoreUnrecoverableDeformations==true. However, this is not exactly accurate
   //   because the effect can be significant. However, the ignore option is given to avoid a full structural analysis of the girder line.
   enum specialBearingIndexType {sbiCLValue=INVALID_INDEX, sbiSingleBearingValue=INVALID_INDEX-1};
   virtual std::vector<BearingElevationDetails> GetBearingElevationDetails(PierIndexType pierIdx,pgsTypes::PierFaceType face, GirderIndexType gdrIdx, bool bIgnoreUnrecoverableDeformations) const = 0;

   // Compute bearing elevation data for each girder along bearing line at edges of girder bottom. Will return two values 0=Left, 1=Right
   virtual std::vector<BearingElevationDetails> GetBearingElevationDetailsAtGirderEdges(PierIndexType pierIdx,pgsTypes::PierFaceType face,GirderIndexType gdrIdx) const = 0;

   // Internally, all bridges start and Abutment 0 and end and abutment n-1. However, users can chose to start at a different pier or abutment
   // for display purposes. This is carried through the UI and reporting
   virtual void GetPierDisplaySettings(pgsTypes::DisplayEndSupportType* pStartPierType, pgsTypes::DisplayEndSupportType* pEndPierType, PierIndexType* pStartPierNumber) const = 0;
};

/*****************************************************************************
INTERFACE
   IMaterials

   Interface to get information about the bridge materials.

DESCRIPTION
   Interface to get information about the bridge materials.
*****************************************************************************/
// {B6904E95-0758-4fe3-A213-BFC0F3203F11}
DEFINE_GUID(IID_IMaterials, 
0xb6904e95, 0x758, 0x4fe3, 0xa2, 0x13, 0xbf, 0xc0, 0xf3, 0x20, 0x3f, 0x11);
class IMaterials
{
public:
   // Returns the concrete strength at an age of 28 days
   virtual Float64 GetSegmentFc28(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetClosureJointFc28(const CSegmentKey& closureKey) const = 0;
   virtual Float64 GetDeckFc28() const = 0;
   virtual Float64 GetRailingSystemFc28(pgsTypes::TrafficBarrierOrientation orientation) const = 0;
   virtual Float64 GetPierFc28(IndexType pierIdx) const = 0;
   virtual Float64 GetLongitudinalJointFc28() const = 0;

   // Returns the secant modulus at an age of 28 days
   virtual Float64 GetSegmentEc28(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetClosureJointEc28(const CSegmentKey& closureKey) const = 0;
   virtual Float64 GetDeckEc28() const = 0;
   virtual Float64 GetRailingSystemEc28(pgsTypes::TrafficBarrierOrientation orientation) const = 0;
   virtual Float64 GetPierEc28(IndexType pierIdx) const = 0;
   virtual Float64 GetLongitudinalJointEc28() const = 0;

   // Returns the weight density of the material at the specified interval. If the component has not
   // been added to the system yet, this method returns 0
   virtual Float64 GetSegmentWeightDensity(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetClosureJointWeightDensity(const CSegmentKey& closureKey,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetDeckWeightDensity(IndexType castingRegionIdx, IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetDiaphragmWeightDensity(IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetRailingSystemWeightDensity(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetLongitudinalJointWeightDensity(IntervalIndexType intervalIdx) const = 0;

   // Returns the age of concrete. Returns 0 if the concrete has not
   // be cast or hasn't attained sufficient strength prior to this interval.
   virtual Float64 GetSegmentConcreteAge(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual Float64 GetClosureJointConcreteAge(const CSegmentKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual Float64 GetDeckConcreteAge(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual Float64 GetRailingSystemAge(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual Float64 GetLongitudinalJointConcreteAge(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType) const = 0;

   // Returns the concrete strength at the middle of an interval
   virtual Float64 GetSegmentFc(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetClosureJointFc(const CSegmentKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetDeckFc(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetRailingSystemFc(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetLongitudinalJointFc(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType = pgsTypes::Middle) const = 0;

   // Returns the design concrete strength at the middle of an interval
   // This differs from the concrete strength methods above in that it takes into account
   // the LimitStateConcreteStrength setting from the project criteria.
   virtual Float64 GetSegmentDesignFc(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetClosureJointDesignFc(const CSegmentKey& closureKey,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetDeckDesignFc(IntervalIndexType intervalIdx) const = 0; // assuming there is only one casting region for models that support design

   // Returns the secant modulus at the middle of an interval
   virtual Float64 GetSegmentEc(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle,const GDRCONFIG* pConfig=nullptr) const = 0;
   virtual Float64 GetClosureJointEc(const CClosureKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetDeckEc(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetRailingSystemEc(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetLongitudinalJointEc(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType = pgsTypes::Middle) const = 0;

   virtual std::pair<Float64,bool> GetSegmentEc(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,const GDRCONFIG* pConfig) const = 0;
   virtual std::pair<Float64,bool> GetClosureJointEc(const CClosureKey& closureKey,IntervalIndexType intervalIdx,Float64 trialFc) const = 0;

   // Returns the concrete density modification factor (LRFD2016 5.4.2.8)
   virtual Float64 GetSegmentLambda(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetClosureJointLambda(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetDeckLambda() const = 0;
   virtual Float64 GetRailingSystemLambda(pgsTypes::TrafficBarrierOrientation orientation) const = 0;
   virtual Float64 GetLongitudinalJointLambda() const = 0;

   // Returns the modulus of rupture at the middle of an interval
   virtual Float64 GetSegmentFlexureFr(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetSegmentShearFr(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetClosureJointFlexureFr(const CSegmentKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetClosureJointShearFr(const CSegmentKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetDeckFlexureFr(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetDeckShearFr(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const = 0;
   virtual Float64 GetLongitudinalJointFlexureFr(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType = pgsTypes::Middle) const = 0;
   virtual Float64 GetLongitudinalJointShearFr(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType = pgsTypes::Middle) const = 0;

   // Returns the aging coefficient during an interval
   virtual Float64 GetSegmentAgingCoefficient(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetClosureJointAgingCoefficient(const CSegmentKey& closureKey,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetDeckAgingCoefficient(IndexType castingRegionIdx, IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetRailingSystemAgingCoefficient(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetLongitudinalJointAgingCoefficient(IntervalIndexType intervalIdx) const = 0;

   // Returns the age adjusted modulus from the middle to the end of an interval
   virtual Float64 GetSegmentAgeAdjustedEc(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetClosureJointAgeAdjustedEc(const CSegmentKey& closureKey,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetDeckAgeAdjustedEc(IndexType castingRegionIdx, IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetRailingSystemAgeAdjustedEc(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetLongitudinalJointAgeAdjustedEc(IntervalIndexType intervalIdx) const = 0;

   // Returns the total free shrinkage at the relative time within the specified interval
   virtual Float64 GetTotalSegmentFreeShrinkageStrain(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType time) const = 0;
   virtual Float64 GetTotalClosureJointFreeShrinkageStrain(const CSegmentKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType time) const = 0;
   virtual Float64 GetTotalDeckFreeShrinkageStrain(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType time) const = 0;
   virtual Float64 GetTotalRailingSystemFreeShrinakgeStrain(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual Float64 GetTotalLongitudinalJointFreeShrinkageStrain(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType time) const = 0;

   virtual std::unique_ptr<WBFL::Materials::ConcreteBaseShrinkageDetails> GetTotalSegmentFreeShrinkageStrainDetails(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType time) const = 0;
   virtual std::unique_ptr<WBFL::Materials::ConcreteBaseShrinkageDetails> GetTotalClosureJointFreeShrinkageStrainDetails(const CSegmentKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType time) const = 0;
   virtual std::unique_ptr<WBFL::Materials::ConcreteBaseShrinkageDetails> GetTotalDeckFreeShrinkageStrainDetails(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType time) const = 0;
   virtual std::unique_ptr<WBFL::Materials::ConcreteBaseShrinkageDetails> GetTotalRailingSystemFreeShrinakgeStrainDetails(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual std::unique_ptr<WBFL::Materials::ConcreteBaseShrinkageDetails> GetTotalLongitudinalJointFreeShrinkageStrainDetails(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType time) const = 0;

   // Returns the free shrinkage occurring within the specified interval
   virtual Float64 GetIncrementalSegmentFreeShrinkageStrain(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetIncrementalClosureJointFreeShrinkageStrain(const CSegmentKey& closureKey,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetIncrementalDeckFreeShrinkageStrain(IndexType castingRegionIdx, IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetIncrementalRailingSystemFreeShrinakgeStrain(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx) const = 0;
   virtual Float64 GetIncrementalLongitudinalJointFreeShrinkageStrain(IntervalIndexType intervalIdx) const = 0;

   virtual INCREMENTALSHRINKAGEDETAILS GetIncrementalSegmentFreeShrinkageStrainDetails(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx) const = 0;
   virtual INCREMENTALSHRINKAGEDETAILS GetIncrementalClosureJointFreeShrinkageStrainDetails(const CSegmentKey& closureKey,IntervalIndexType intervalIdx) const = 0;
   virtual INCREMENTALSHRINKAGEDETAILS GetIncrementalDeckFreeShrinkageStrainDetails(IndexType castingRegionIdx, IntervalIndexType intervalIdx) const = 0;
   virtual INCREMENTALSHRINKAGEDETAILS GetIncrementalRailingSystemFreeShrinakgeStrainDetails(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx) const = 0;
   virtual INCREMENTALSHRINKAGEDETAILS GetIncrementalLongitudinalJointFreeShrinkageStrainDetails(IntervalIndexType intervalIdx) const = 0;

   // Autogenous shrinkage strain
   virtual Float64 GetSegmentAutogenousShrinkage(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetClosureJointAutogenousShrinkage(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetDeckAutogenousShrinkage() const = 0;

   // Returns the creep coefficient at the specified time (timeType) in interval (intervalIdx) for a loading
   // occurring at time (loadingTimeType) in interval (loadingIntervalIdx). 
   virtual Float64 GetSegmentCreepCoefficient(const CSegmentKey& segmentKey,IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual Float64 GetClosureJointCreepCoefficient(const CSegmentKey& closureKey,IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual Float64 GetDeckCreepCoefficient(IndexType castingRegionIdx, IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual Float64 GetRailingSystemCreepCoefficient(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual Float64 GetLongitudinalJointCreepCoefficient(IntervalIndexType loadingIntervalIdx, pgsTypes::IntervalTimeType loadingTimeType, IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType) const = 0;

   virtual std::unique_ptr<WBFL::Materials::ConcreteBaseCreepDetails> GetSegmentCreepCoefficientDetails(const CSegmentKey& segmentKey,IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual std::unique_ptr<WBFL::Materials::ConcreteBaseCreepDetails> GetClosureJointCreepCoefficientDetails(const CSegmentKey& closureKey,IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual std::unique_ptr<WBFL::Materials::ConcreteBaseCreepDetails> GetDeckCreepCoefficientDetails(IndexType castingRegionIdx, IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual std::unique_ptr<WBFL::Materials::ConcreteBaseCreepDetails> GetRailingSystemCreepCoefficientDetails(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const = 0;
   virtual std::unique_ptr<WBFL::Materials::ConcreteBaseCreepDetails> GetLongitudinalJointCreepCoefficientDetails(IntervalIndexType loadingIntervalIdx, pgsTypes::IntervalTimeType loadingTimeType, IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType) const = 0;

   // Segment Concrete
   virtual pgsTypes::ConcreteType GetSegmentConcreteType(const CSegmentKey& segmentKey) const = 0;
   virtual bool DoesSegmentConcreteHaveAggSplittingStrength(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentConcreteAggSplittingStrength(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentStrengthDensity(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentMaxAggrSize(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentConcreteFiberLength(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentEccK1(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentEccK2(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentCreepK1(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentCreepK2(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentShrinkageK1(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentShrinkageK2(const CSegmentKey& segmentKey) const = 0;
   virtual const std::unique_ptr<WBFL::Materials::ConcreteBase>& GetSegmentConcrete(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentConcreteFirstCrackingStrength(const CSegmentKey& segmentKey) const = 0; // PCI UHPC f_fc
   virtual Float64 GetSegmentConcreteInitialEffectiveCrackingStrength(const CSegmentKey& segmentKey) const = 0; // UHPC ft,cri
   virtual Float64 GetSegmentConcreteDesignEffectiveCrackingStrength(const CSegmentKey& segmentKey) const = 0; // UHPC ft,cr
   virtual Float64 GetSegmentConcreteCrackLocalizationStrength(const CSegmentKey& segmentKey) const = 0; // UHPC ft,loc
   virtual Float64 GetSegmentConcreteCrackLocalizationStrain(const CSegmentKey& segmentKey) const = 0; // UHPC et,loc
   virtual Float64 GetSegmentConcreteFiberOrientationReductionFactor(const CSegmentKey& segmentKey) const = 0; // UHPC gamma,u

   // Closure Joint Concrete
   virtual pgsTypes::ConcreteType GetClosureJointConcreteType(const CClosureKey& closureKey) const = 0;
   virtual bool DoesClosureJointConcreteHaveAggSplittingStrength(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetClosureJointConcreteAggSplittingStrength(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetClosureJointStrengthDensity(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetClosureJointMaxAggrSize(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetClosureJointConcreteFiberLength(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetClosureJointEccK1(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetClosureJointEccK2(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetClosureJointCreepK1(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetClosureJointCreepK2(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetClosureJointShrinkageK1(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetClosureJointShrinkageK2(const CClosureKey& closureKey) const = 0;
   virtual const std::unique_ptr<WBFL::Materials::ConcreteBase>& GetClosureJointConcrete(const CClosureKey& closureKey) const = 0;

   // Deck Concrete
   virtual pgsTypes::ConcreteType GetDeckConcreteType() const = 0;
   virtual bool DoesDeckConcreteHaveAggSplittingStrength() const = 0;
   virtual Float64 GetDeckConcreteAggSplittingStrength() const = 0;
   virtual Float64 GetDeckMaxAggrSize() const = 0;
   virtual Float64 GetDeckStrengthDensity() const = 0;
   virtual Float64 GetDeckEccK1() const = 0;
   virtual Float64 GetDeckEccK2() const = 0;
   virtual Float64 GetDeckCreepK1() const = 0;
   virtual Float64 GetDeckCreepK2() const = 0;
   virtual Float64 GetDeckShrinkageK1() const = 0;
   virtual Float64 GetDeckShrinkageK2() const = 0;
   virtual const std::unique_ptr<WBFL::Materials::ConcreteBase>& GetDeckConcrete(IndexType castingRegionIdx) const = 0;

   // Longitudinal Joint
   virtual pgsTypes::ConcreteType GetLongitudinalJointConcreteType() const = 0;
   virtual bool DoesLongitudinalJointConcreteHaveAggSplittingStrength() const = 0;
   virtual Float64 GetLongitudinalJointConcreteAggSplittingStrength() const = 0;
   virtual Float64 GetLongitudinalJointStrengthDensity() const = 0;
   virtual Float64 GetLongitudinalJointMaxAggrSize() const = 0;
   virtual Float64 GetLongitudinalJointEccK1() const = 0;
   virtual Float64 GetLongitudinalJointEccK2() const = 0;
   virtual Float64 GetLongitudinalJointCreepK1() const = 0;
   virtual Float64 GetLongitudinalJointCreepK2() const = 0;
   virtual Float64 GetLongitudinalJointShrinkageK1() const = 0;
   virtual Float64 GetLongitudinalJointShrinkageK2() const = 0;
   virtual const std::unique_ptr<WBFL::Materials::ConcreteBase>& GetLongitudinalJointConcrete() const = 0;


   // Prestressing Strand
   virtual const WBFL::Materials::PsStrand* GetStrandMaterial(const CSegmentKey& segmentKey,pgsTypes::StrandType strandType) const = 0;
   virtual Float64 GetIncrementalStrandRelaxation(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,Float64 fpso,pgsTypes::StrandType strandType) const = 0;
   virtual INCREMENTALRELAXATIONDETAILS GetIncrementalStrandRelaxationDetails(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,Float64 fpso,pgsTypes::StrandType strandType) const = 0;

   // PT Tendon - field installed
   virtual const WBFL::Materials::PsStrand* GetGirderTendonMaterial(const CGirderKey& girderKey) const = 0;
   virtual Float64 GetGirderTendonIncrementalRelaxation(const CGirderKey& girderKey,DuctIndexType ductIdx,IntervalIndexType intervalIdx,Float64 fpso) const = 0;
   virtual INCREMENTALRELAXATIONDETAILS GetGirderTendonIncrementalRelaxationDetails(const CGirderKey& girderKey,DuctIndexType ductIdx,IntervalIndexType intervalIdx,Float64 fpso) const = 0;

   // PT Tendon - plant installed
   virtual const WBFL::Materials::PsStrand* GetSegmentTendonMaterial(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentTendonIncrementalRelaxation(const CSegmentKey& segmentKey, DuctIndexType ductIdx, IntervalIndexType intervalIdx, Float64 fpso) const = 0;
   virtual INCREMENTALRELAXATIONDETAILS GetSegmentTendonIncrementalRelaxationDetails(const CSegmentKey& segmentKey, DuctIndexType ductIdx, IntervalIndexType intervalIdx, Float64 fpso) const = 0;

   // Properties of Precast Segment Longitudinal Rebar
   virtual void GetSegmentLongitudinalRebarProperties(const CSegmentKey& segmentKey,Float64* pE,Float64 *pFy,Float64* pFu) const = 0;
   virtual std::_tstring GetSegmentLongitudinalRebarName(const CSegmentKey& segmentKey) const = 0;
   virtual void GetSegmentLongitudinalRebarMaterial(const CSegmentKey& segmentKey,WBFL::Materials::Rebar::Type* pType,WBFL::Materials::Rebar::Grade* pGrade) const = 0;

   virtual void GetClosureJointLongitudinalRebarProperties(const CClosureKey& closureKey,Float64* pE,Float64 *pFy,Float64* pFu) const = 0;
   virtual std::_tstring GetClosureJointLongitudinalRebarName(const CClosureKey& closureKey) const = 0;
   virtual void GetClosureJointLongitudinalRebarMaterial(const CClosureKey& closureKey,WBFL::Materials::Rebar::Type* pType,WBFL::Materials::Rebar::Grade* pGrade) const = 0;

   // Properties of precast Segment Transverse Rebar
   virtual void GetSegmentTransverseRebarProperties(const CSegmentKey& segmentKey,Float64* pE,Float64 *pFy,Float64* pFu) const = 0;
   virtual std::_tstring GetSegmentTransverseRebarName(const CSegmentKey& segmentKey) const = 0;
   virtual void GetSegmentTransverseRebarMaterial(const CSegmentKey& segmentKey,WBFL::Materials::Rebar::Type* pType,WBFL::Materials::Rebar::Grade* pGrade) const = 0;

   virtual void GetClosureJointTransverseRebarProperties(const CClosureKey& closureKey,Float64* pE,Float64 *pFy,Float64* pFu) const = 0;
   virtual std::_tstring GetClosureJointTransverseRebarName(const CClosureKey& closureKey) const = 0;
   virtual void GetClosureJointTransverseRebarMaterial(const CClosureKey& closureKey,WBFL::Materials::Rebar::Type* pType,WBFL::Materials::Rebar::Grade* pGrade) const = 0;

   // Rebar properties for deck
   virtual void GetDeckRebarProperties(Float64* pE,Float64 *pFy,Float64* pFu) const = 0;
   virtual std::_tstring GetDeckRebarName() const = 0;
   virtual void GetDeckRebarMaterial(WBFL::Materials::Rebar::Type* pType,WBFL::Materials::Rebar::Grade* pGrade) const = 0;

   // Material Properties Calculations
   virtual Float64 GetFlexureModRupture(Float64 fc,pgsTypes::ConcreteType type) const = 0;
   virtual Float64 GetShearModRupture(Float64 fc,pgsTypes::ConcreteType type) const = 0;

   virtual Float64 GetSegmentFlexureFrCoefficient(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentShearFrCoefficient(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetClosureJointFlexureFrCoefficient(const CClosureKey& closureKey) const = 0;
   virtual Float64 GetClosureJointShearFrCoefficient(const CClosureKey& closureKey) const = 0;

   virtual Float64 GetEconc(pgsTypes::ConcreteType type,Float64 fc,Float64 density,Float64 K1,Float64 K2) const = 0;

   // Returns true if there is UHPC concrete used in the model
   virtual bool HasUHPC() const = 0;
};

/*****************************************************************************
INTERFACE
   ILongRebarGeometry

   Interface for getting the geometry of longitudinal rebars in a girder

DESCRIPTION
   Interface for getting the rebar geometry.  

*****************************************************************************/
// {C2EE02C6-1785-11d3-AD6C-00105A9AF985}
DEFINE_GUID(IID_ILongRebarGeometry, 
0xc2ee02c6, 0x1785, 0x11d3, 0xad, 0x6c, 0x0, 0x10, 0x5a, 0x9a, 0xf9, 0x85);
class ILongRebarGeometry
{
public:
   /// @brief The bars at a section of the segment or the closure joint, in girder section coordinates
   virtual WBFL::GenericBridge::RebarSection GetRebars(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetAsBottomHalf(const pgsPointOfInterest& poi,bool bDevAdjust) const = 0; // Fig. 5.7.3.4.2-3 (pre2017: 5.8.3.4.2-3)
   virtual Float64 GetAsTopHalf(const pgsPointOfInterest& poi,bool bDevAdjust) const = 0; // Fig. 5.7.3.4.2-3
   virtual Float64 GetAsGirderTopHalf(const pgsPointOfInterest& poi,bool bDevAdjust) const = 0; // Fig. 5.7.3.4.2-3
   virtual Float64 GetAsDeckTopHalf(const pgsPointOfInterest& poi,bool bDevAdjust) const = 0; // Fig. 5.7.3.4.2-3
   virtual Float64 GetDevLengthFactor(const pgsPointOfInterest& poi,const WBFL::GenericBridge::RebarInSection& bar) const = 0;
   virtual Float64 GetDevLengthFactor(const pgsPointOfInterest& poi,const WBFL::GenericBridge::RebarInSection& bar, pgsTypes::ConcreteType type, Float64 fc, bool isFct, Float64 Fct) const = 0;

   virtual Float64 GetPPRTopHalf(const pgsPointOfInterest& poi,const GDRCONFIG* pConfig=nullptr) const = 0;
   virtual Float64 GetPPRBottomHalf(const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;

   // returns the nominal cover to the top mat of deck rebar, measured from
   // the top of the deck (including sacrificial depth)
   virtual Float64 GetCoverTopMat() const = 0;

   // returns the location of the top mat of deck rebar, measured from the bottom of the deck
   virtual Float64 GetTopMatLocation(const pgsPointOfInterest& poi,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory) const = 0;

   // returns the area of top mat deck rebar
   virtual Float64 GetAsTopMat(const pgsPointOfInterest& poi,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory) const = 0;

   // returns the nominal cover to the bottom mat of deck rebar, measured from
   // the bottom of the deck slab
   virtual Float64 GetCoverBottomMat() const = 0;

   // returns the location of the bottom mat of deck rebar, measured from the bottom of the deck
   virtual Float64 GetBottomMatLocation(const pgsPointOfInterest& poi,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory) const = 0;

   // returns the area of bottom mat deck rebar based
   virtual Float64 GetAsBottomMat(const pgsPointOfInterest& poi,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory) const = 0;

   virtual void GetDeckReinforcing(const pgsPointOfInterest& poi,pgsTypes::DeckRebarMatType matType,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory,bool bAdjForDevLength,Float64* pAs,Float64* pYb) const = 0;


   /// @brief The bars of a segment. The bridge model owns them. Locations are measured from the start of the segment.
   virtual const WBFL::GenericBridge::RebarLayout& GetRebarLayout(const CSegmentKey& segmentKey) const = 0;

   /// @brief The bars of the closure joint after a segment. Locations are measured from the start of the segment.
   virtual const WBFL::GenericBridge::RebarLayout& GetClosureJointRebarLayout(const CClosureKey& closureKey) const = 0;

   // distFromBottom below is used to determine whether the rebar location factor per LRFD 5.10.8.2.1b should be increased. This used to be a bool (isTopBar), but is now a float to allow the LRFD module to make the determination.
   virtual WBFL::LRFD::REBARDEVLENGTHDETAILS GetSegmentRebarDevelopmentLengthDetails(const CSegmentKey& segmentKey, const WBFL::GenericBridge::RebarRow& row, pgsTypes::ConcreteType type, Float64 fc, bool isFct, Float64 Fct, bool bEpoxyCoated, bool bMeetsCoverRequirements) const = 0;
   virtual WBFL::LRFD::REBARDEVLENGTHDETAILS GetDeckRebarDevelopmentLengthDetails(const WBFL::Materials::Rebar& rebar, pgsTypes::ConcreteType type, Float64 fc, bool isFct, Float64 Fct, bool bEpoxyCoated, bool bMeetsCoverRequirements) const = 0;

   virtual bool IsAnchored(const pgsPointOfInterest& poi) const = 0;
};

/*****************************************************************************
INTERFACE
   IStirrupGeometry

   Interface for getting the stirrup geometry.

DESCRIPTION
   Interface for getting the stirrup geometry.  The geometry is
   the stirrup spacing and area
*****************************************************************************/
// {1FFE79BE-9545-11d2-AC7B-00105A9AF985}
DEFINE_GUID(IID_IStirrupGeometry, 
0x1ffe79be, 0x9545, 0x11d2, 0xac, 0x7b, 0x0, 0x10, 0x5a, 0x9a, 0xf9, 0x85);
class IStirrupGeometry
{
public:
   // Primary bar zones
   virtual bool AreStirrupZonesSymmetrical(const CSegmentKey& segmentKey) const = 0;

   // zone get is zero-based. 
   // zones are sorted left->right across entire girder
   // zones may, or may not, be symmetric about mid-girder
   virtual ZoneIndexType GetPrimaryZoneCount(const CSegmentKey& segmentKey) const = 0;
   virtual void GetPrimaryZoneBounds(const CSegmentKey& segmentKey, ZoneIndexType zone, Float64* start, Float64* end) const = 0;
   virtual void GetPrimaryVertStirrupBarInfo(const CSegmentKey& segmentKey,ZoneIndexType zone, WBFL::Materials::Rebar::Size* pSize, Float64* pCount, Float64* pSpacing) const = 0;
   virtual Float64 GetPrimaryHorizInterfaceBarCount(const CSegmentKey& segmentKey,ZoneIndexType zone) const = 0;
   virtual WBFL::Materials::Rebar::Size GetPrimaryConfinementBarSize(const CSegmentKey& segmentKey,ZoneIndexType zone) const = 0;

   // Horizontal Interface additional bar zones
   // zone get is zero-based. 
   // zones are sorted left->right 
   // zones may, or may not, be symmetric about mid-girder
   virtual ZoneIndexType GetHorizInterfaceZoneCount(const CSegmentKey& segmentKey) const = 0;
   virtual void GetHorizInterfaceZoneBounds(const CSegmentKey& segmentKey, ZoneIndexType zone, Float64* start, Float64* end) const = 0;
   virtual void GetHorizInterfaceBarInfo(const CSegmentKey& segmentKey,ZoneIndexType zone, WBFL::Materials::Rebar::Size* pSize, Float64* pCount, Float64* pSpacing) const = 0;

   // Additional splitting and confinement bars
   virtual void GetAddSplittingBarInfo(const CSegmentKey& segmentKey, WBFL::Materials::Rebar::Size* pSize, Float64* pZoneLength, Float64* pnBars, Float64* pSpacing) const = 0;
   virtual void GetAddConfinementBarInfo(const CSegmentKey& segmentKey, WBFL::Materials::Rebar::Size* pSize, Float64* pZoneLength, Float64* pSpacing) const = 0;

   // Calculated bar values at poi's
   // Vertical shear
   virtual Float64 GetVertStirrupAvs(const pgsPointOfInterest& poi, WBFL::Materials::Rebar::Size* pSize, Float64* pSingleBarArea, Float64* pCount, Float64* pSpacing) const = 0;
   virtual Float64 GetVertStirrupBarNominalDiameter(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetAlpha(const pgsPointOfInterest& poi) const = 0; // stirrup angle=90 for vertical

   // Horizontal interface shear
   virtual bool DoStirrupsEngageDeck(const CSegmentKey& segmentKey) const = 0;
   virtual bool DoAllPrimaryStirrupsEngageDeck(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetPrimaryHorizInterfaceBarSpacing(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetPrimaryHorizInterfaceAvs(const pgsPointOfInterest& poi, WBFL::Materials::Rebar::Size* pSize, Float64* pSingleBarArea, Float64* pCount, Float64* pSpacing) const = 0;
   virtual Float64 GetPrimaryHorizInterfaceBarCount(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetAdditionalHorizInterfaceBarSpacing(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetAdditionalHorizInterfaceAvs(const pgsPointOfInterest& poi, WBFL::Materials::Rebar::Size* pSize, Float64* pSingleBarArea, Float64* pCount, Float64* pSpacing) const = 0;
   virtual Float64 GetAdditionalHorizInterfaceBarCount(const pgsPointOfInterest& poi) const = 0;

   // Total area of splitting shear steel between two points along the girder
   virtual Float64 GetSplittingAv(const CSegmentKey& segmentKey,Float64 start,Float64 end) const = 0;
   virtual Float64 GetConfinementAv(const CSegmentKey& segmentKey, Float64 start, Float64 end) const = 0;

   // Processed confinement bar information - returns max bar size/min spacing in required zone length at both ends of girder
   virtual void GetStartConfinementBarInfo(const CSegmentKey& segmentKey, Float64 requiredZoneLength, WBFL::Materials::Rebar::Size* pSize, Float64* pProvidedZoneLength, Float64* pSpacing) const = 0;
   virtual void GetEndConfinementBarInfo(const CSegmentKey& segmentKey, Float64 requiredZoneLength, WBFL::Materials::Rebar::Size* pSize, Float64* pProvidedZoneLength, Float64* pSpacing) const = 0;

   // Returns true if the stirrup layout geometry is ok
   virtual bool AreStirrupZoneLengthsCompatible(const CGirderKey& girderKey) const = 0;
};

// The part of a debonded strand that is bonded to the concrete, measured from the start of the segment
struct BondedRegion
{
   Float64 Start = 0; // end of the debonding at the start of the segment
   Float64 End = 0;   // start of the debonding at the end of the segment
};

/*****************************************************************************
INTERFACE
   IStrandGeometry

   Interface for getting the prestressing strand geometry.

DESCRIPTION
   Interface for getting the prestressing strand geometry.  The geometry is
   the strand slope and eccentricities.
*****************************************************************************/
//
// Options for development length computation. Approximate was added because the vertical shear design algorithm
// was very slow using the accurate method, but it gave much better results. Hence, a speed/accuracy compromise.
enum DevelopmentAdjustmentType {dlaNone, dlaApproximate, dlaAccurate};

// {99B7A322-67A8-11d2-883A-006097C68A9C}
DEFINE_GUID(IID_IStrandGeometry, 
0x99b7a322, 0x67a8, 0x11d2, 0x88, 0x3a, 0x0, 0x60, 0x97, 0xc6, 0x8a, 0x9c);
class IStrandGeometry
{
public:
   // Returns the centroid of the prestressing steel in Girder Section Coordinates (0,0 at top CL of girder)
   virtual WBFL::Geometry::Point2d GetStrandCG(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bIncTemp, const GDRCONFIG* pConfig=nullptr) const = 0;
   virtual WBFL::Geometry::Point2d GetStrandCG(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig=nullptr) const = 0;

   // Eccentricity values greater than zero indicate the strands are below the cg of the section. 
   // (+ eccentricity, strands in bottom, - eccentricity, strands in top)
   // Returns the geometric eccentricity of prestressing strands for the various strand types for the specified configuration.
   // Eccentricity is measured with respect to the centroid of the section at the specified interval
   // ecc.X() > 0 means the strands are to the right of the centroid. ecc.Y() > 0 means the strands are below the centroid.
   virtual WBFL::Geometry::Point2d GetEccentricity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bIncTemp, const GDRCONFIG* pConfig=nullptr) const = 0;
   virtual WBFL::Geometry::Point2d GetEccentricity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig=nullptr) const = 0;

   // Returns the geometric eccentricity of prestressing strands for the various strand types.
   // Eccentricity is measured with respect to the centroid of the specified section type at the specified interval
   virtual WBFL::Geometry::Point2d GetEccentricity(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bIncTemp, const GDRCONFIG* pConfig=nullptr) const = 0;
   virtual WBFL::Geometry::Point2d GetEccentricity(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig=nullptr) const = 0;

   // gets a profile view of a strand
   virtual std::vector<WBFL::Geometry::Point2d> GetStrandProfile(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType, StrandIndexType strandIdx) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetStrandProfile(const CPrecastSegmentData* pSegment, const CStrandData* pStrands, pgsTypes::StrandType strandType, StrandIndexType strandIdx) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetStrandCGProfile(const CSegmentKey& segmentKey, bool bIncTemp) const = 0;

   // Returns the steepest slope at a point of interest for the harped strands. Slope is in the form 1:n (rise:run). This method returns n.
   // Slopes upward to the right have positive value (Slope is < 0 at left end of girder and > 0 at right end of girder
   // for normal configuration of harped strands)
   virtual Float64 GetMaxStrandSlope(const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;

   // Returns the steepest slope of the harped strands. Slope is in the form 1:n (rise:run). This method returns n.
   // Slopes upward to the right have positive value (Slope is < 0 at left end of girder and > 0 at right end of girder
   // for normal configuration of harped strands)
   virtual Float64 GetMaxStrandSlope(const CSegmentKey& segmentKey) const = 0;

   // Returns the average slope of the harped strands. Slope is in the form 1:n (rise:run). This method returns n.
   // Slopes upward to the right have positive value (Slope is < 0 at left end of girder and > 0 at right end of girder
   // for normal configuration of harped strands)
   virtual Float64 GetAvgStrandSlope(const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;


   virtual Float64 GetApsBottomHalf(const pgsPointOfInterest& poi,DevelopmentAdjustmentType devAdjust, const GDRCONFIG* pConfig = nullptr) const = 0; // Fig. 5.8.3.4.2-3
   virtual Float64 GetApsTopHalf(const pgsPointOfInterest& poi,DevelopmentAdjustmentType devAdjust, const GDRCONFIG* pConfig = nullptr) const = 0; // Fig. 5.8.3.4.2-3

   virtual Float64 GetXferApsBottomHalf(const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetXferApsTopHalf(const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;

   // needed for debond percentage check
   virtual StrandIndexType GetNumStrandsBottomHalf(const pgsPointOfInterest& poi, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig = nullptr) const = 0;

   virtual StrandIndexType GetMaxNumPermanentStrands(const CSegmentKey& segmentKey) const = 0;
   virtual StrandIndexType GetMaxNumPermanentStrands(LPCTSTR strGirderName) const = 0;
   // Gets the number of straight and harped strands if the total number of permanent strands is used for input.
   // Empty if the girder's fill sequence can't have this total. GetNext/GetPreviousNumPermanentStrands give the totals that it can have.
   virtual std::optional<PermanentStrandCount> ComputeNumPermanentStrands(StrandIndexType totalPermanent,const CSegmentKey& segmentKey) const = 0;
   virtual std::optional<PermanentStrandCount> ComputeNumPermanentStrands(StrandIndexType totalPermanent,LPCTSTR strGirderName) const = 0;
   // get next and previous number of strands - return INVALID_INDEX if at end
   virtual StrandIndexType GetNextNumPermanentStrands(const CSegmentKey& segmentKey,StrandIndexType curNum) const = 0;
   virtual StrandIndexType GetNextNumPermanentStrands(LPCTSTR strGirderName,StrandIndexType curNum) const = 0;
   virtual StrandIndexType GetPreviousNumPermanentStrands(const CSegmentKey& segmentKey,StrandIndexType curNum) const = 0;
   virtual StrandIndexType GetPreviousNumPermanentStrands(LPCTSTR strGirderName,StrandIndexType curNum) const = 0;
   // Compute strand Indices as in girder library for given filled strands
   virtual std::vector<StrandIndexType> ComputePermanentStrandIndices(const CSegmentKey& segmentKey, pgsTypes::StrandType strType) const = 0;
   virtual std::vector<StrandIndexType> ComputePermanentStrandIndices(LPCTSTR strGirderName,const PRESTRESSCONFIG& rconfig, pgsTypes::StrandType strType) const = 0;

   // Functions to compute ordered strand filling for straight/harped/temporary fill orders
   virtual bool IsValidNumStrands(const CSegmentKey& segmentKey,pgsTypes::StrandType type,StrandIndexType curNum) const = 0;
   virtual bool IsValidNumStrands(LPCTSTR strGirderName,pgsTypes::StrandType type,StrandIndexType curNum) const = 0;
   virtual StrandIndexType GetNextNumStrands(const CSegmentKey& segmentKey,pgsTypes::StrandType type,StrandIndexType curNum) const = 0;
   virtual StrandIndexType GetNextNumStrands(LPCTSTR strGirderName,pgsTypes::StrandType type,StrandIndexType curNum) const = 0;
   virtual StrandIndexType GetPrevNumStrands(const CSegmentKey& segmentKey,pgsTypes::StrandType type,StrandIndexType curNum) const = 0;
   virtual StrandIndexType GetPrevNumStrands(LPCTSTR strGirderName,pgsTypes::StrandType type,StrandIndexType curNum) const = 0;

   // Function to compute a strand fill array using grid index (as used in in PRESTRESSCONFIG) from an ordered fill of Ns strands
   virtual ConfigStrandFillVector ComputeStrandFill(const CSegmentKey& segmentKey,pgsTypes::StrandType type,StrandIndexType Ns) const = 0;
   virtual ConfigStrandFillVector ComputeStrandFill(LPCTSTR strGirderName,pgsTypes::StrandType type,StrandIndexType Ns) const = 0;

   // Conversions from/to sequential fill index to grid fill index (as used in in PRESTRESSCONFIG). A single grid entry can have two strands
   virtual GridIndexType SequentialFillToGridFill(LPCTSTR strGirderName,pgsTypes::StrandType type,StrandIndexType StrandNo) const = 0;
   virtual void GridFillToSequentialFill(LPCTSTR strGirderName,pgsTypes::StrandType type,GridIndexType gridIdx, StrandIndexType* pStrandNo1, StrandIndexType* pStrandNo2) const = 0;

   virtual void GridPositionToStrandPosition(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType, GridIndexType gridIdx, StrandIndexType* pStrandNo1, StrandIndexType* pStrandNo2) const = 0;

   virtual StrandIndexType GetStrandCount(const CSegmentKey& segmentKey,pgsTypes::StrandType type,const GDRCONFIG* pConfig = nullptr) const = 0;

   /// Returns the number of strands at a POI. The first value in the returned pair is the total number of strands at the poi and the second value is the number of strands that have debonding
   virtual std::pair<StrandIndexType, StrandIndexType> GetStrandCount(const pgsPointOfInterest& poi, IntervalIndexType intervalIdx, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig=nullptr) const = 0;
   virtual StrandIndexType GetMaxStrands(const CSegmentKey& segmentKey,pgsTypes::StrandType type) const = 0;
   virtual StrandIndexType GetMaxStrands(LPCTSTR strGirderName,pgsTypes::StrandType type) const = 0;

   /// Gets the strand area at a poi (deducts the area of debonded strands if bonding has not yet began at the poi)
   virtual Float64 GetStrandArea(const pgsPointOfInterest& poi,IntervalIndexType intervalIdx,pgsTypes::StrandType strandType, const GDRCONFIG* pConfig = nullptr) const = 0;

   virtual Float64 GetPjack(const CSegmentKey& segmentKey,pgsTypes::StrandType type,const GDRCONFIG* pConfig=nullptr) const = 0;
   virtual Float64 GetPjack(const CSegmentKey& segmentKey,bool bIncTemp) const = 0;

   virtual Float64 GetJackingStress(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig = nullptr) const = 0;

   virtual WBFL::Geometry::Point2d GetStrandPosition(const pgsPointOfInterest& poi, StrandIndexType strandIdx,pgsTypes::StrandType type) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetStrandPositions(const pgsPointOfInterest& poi, pgsTypes::StrandType type) const = 0;
   virtual WBFL::Geometry::Point2d GetStrandPositionEx(const pgsPointOfInterest& poi, StrandIndexType strandIdx,pgsTypes::StrandType type, const PRESTRESSCONFIG& rconfig) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetStrandPositionsEx(const pgsPointOfInterest& poi,const PRESTRESSCONFIG& rconfig, pgsTypes::StrandType type) const = 0; 
   virtual std::vector<WBFL::Geometry::Point2d> GetStrandPositionsEx(LPCTSTR strGirderName, Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const PRESTRESSCONFIG& rconfig, pgsTypes::StrandType type, pgsTypes::MemberEndType endType) const = 0;

   // Harped strands can be forced to be straight along their length
   virtual bool GetAreHarpedStrandsForcedStraight(const CSegmentKey& segmentKey) const = 0;

   // Many of the harped strand geometry methods require the height of the girder segment at
   // the start, end, and harp points. This method gets these values for the current girder
   virtual void GetHarpedStrandControlHeights(const CSegmentKey& segmentKey,Float64* pHgStart,Float64* pHgHp1,Float64* pHgHp2,Float64* pHgEnd) const = 0;

   // harped vertical offsets are measured from original strand locations in strand grid
   virtual void GetHarpStrandOffsets(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,Float64* pOffsetEnd,Float64* pOffsetHp) const = 0;
   virtual void GetHarpedEndOffsetBounds(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,Float64* DownwardOffset, Float64* UpwardOffset) const = 0;
   virtual void GetHarpedEndOffsetBoundsEx(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,StrandIndexType Nh, Float64* DownwardOffset, Float64* UpwardOffset) const = 0;
   virtual void GetHarpedEndOffsetBoundsEx(LPCTSTR strGirderName, pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType, Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd, const ConfigStrandFillVector& rHarpedFillArray, Float64* DownwardOffset, Float64* UpwardOffset) const = 0;
   virtual void GetHarpedHpOffsetBounds(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,Float64* DownwardOffset, Float64* UpwardOffset) const = 0;
   virtual void GetHarpedHpOffsetBoundsEx(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,StrandIndexType Nh, Float64* DownwardOffset, Float64* UpwardOffset) const = 0;
   virtual void GetHarpedHpOffsetBoundsEx(LPCTSTR strGirderName, pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType, Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd, const ConfigStrandFillVector& rHarpedFillArray, Float64* DownwardOffset, Float64* UpwardOffset) const = 0;

   virtual Float64 GetHarpedEndOffsetIncrement(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetHarpedHpOffsetIncrement(const CSegmentKey& segmentKey) const = 0;

   virtual void GetHarpingPointLocations(const CSegmentKey& segmentKey,Float64* lhp,Float64* rhp) const = 0;
   virtual void GetHarpingPointLocations(const CSegmentKey& segmentKey,Float64* pX1,Float64* pX2,Float64* pX3,Float64* pX4) const = 0;
   virtual void GetHighestHarpedStrandLocationEnds(const CSegmentKey& segmentKey,Float64* pElevation) const = 0;
   virtual void GetHighestHarpedStrandLocationHPs(const CSegmentKey& segmentKey,Float64* pElevation) const = 0;
   virtual Float64 GetHarpedEndOffsetIncrement(LPCTSTR strGirderName, pgsTypes::AdjustableStrandType adjType) const = 0;
   virtual Float64 GetHarpedHpOffsetIncrement(LPCTSTR strGirderName, pgsTypes::AdjustableStrandType adjType) const = 0;

   virtual IndexType GetNumHarpPoints(const CSegmentKey& segmentKey) const = 0;

   virtual StrandIndexType GetNumExtendedStrands(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,pgsTypes::StrandType standType) const = 0;
   virtual bool IsExtendedStrand(const CSegmentKey& segmentKey,pgsTypes::MemberEndType end,StrandIndexType strandIdx,pgsTypes::StrandType strandType,const GDRCONFIG* pConfig=nullptr) const = 0;
   virtual bool IsExtendedStrand(const pgsPointOfInterest& poi,StrandIndexType strandIdx,pgsTypes::StrandType strandType,const GDRCONFIG* pConfig=nullptr) const = 0;

   // Returns where the bond of a debonded strand starts and ends. There is no region if the strand isn't debonded. It is bonded over
   // the full length of the segment then.
   [[nodiscard]] virtual std::optional<BondedRegion> GetBondedRegion(const CSegmentKey& segmentKey,StrandIndexType strandIdx,pgsTypes::StrandType strandType,const GDRCONFIG* pConfig) const = 0;

   // Returns true if the strand is debonded at the point of interest
   virtual bool IsStrandDebonded(const pgsPointOfInterest& poi,StrandIndexType strandIdx,pgsTypes::StrandType strandType, const GDRCONFIG* pConfig=nullptr) const = 0;
   virtual StrandIndexType GetNumDebondedStrands(const CSegmentKey& segmentKey,pgsTypes::StrandType strandType, pgsTypes::DebondMemberEndType dbendType, const GDRCONFIG* pConfig=nullptr) const = 0;
   virtual RowIndexType GetNumRowsWithStrand(const pgsPointOfInterest& poi,pgsTypes::StrandType strandType ) const = 0;
   virtual StrandIndexType GetNumStrandInRow(const pgsPointOfInterest& poi,RowIndexType rowIdx,pgsTypes::StrandType strandType ) const = 0;
   virtual std::vector<StrandIndexType> GetStrandsInRow(const pgsPointOfInterest& poi, RowIndexType rowIdx, pgsTypes::StrandType strandType ) const = 0;
   virtual StrandIndexType GetNumDebondedStrandsInRow(const pgsPointOfInterest& poi,RowIndexType rowIdx,pgsTypes::StrandType strandType ) const = 0;

   // returns true if one of the exterior strands in the specified row is debonded at the poi
   virtual bool IsExteriorStrandDebondedInRow(const pgsPointOfInterest& poi,RowIndexType rowIdx,pgsTypes::StrandType strandType ) const = 0;

   // returns true if one of the exterior strands in the specified row and web is debonded at the poi. this method should only be used for multi-web
   // sections without bottom flanges (such as double T, triple tees, and channel beams).
   virtual bool IsExteriorWebStrandDebondedInRow(const pgsPointOfInterest& poi, WebIndexType webIdx,RowIndexType rowIdx, pgsTypes::StrandType strandType) const = 0;
   virtual Float64 GetUnadjustedStrandRowElevation(const pgsPointOfInterest& poi,RowIndexType rowIdx,pgsTypes::StrandType strandType ) const = 0;

   virtual bool HasDebonding(const CSegmentKey& segmentKey, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual bool IsDebondingSymmetric(const CSegmentKey& segmentKey, const GDRCONFIG* pConfig = nullptr) const = 0;

   // these functions return the data for the number of strands given (used during design)
   virtual RowIndexType GetNumRowsWithStrand(const pgsPointOfInterest& poi,StrandIndexType nStrands,pgsTypes::StrandType strandType ) const = 0;
   virtual StrandIndexType GetNumStrandInRow(const pgsPointOfInterest& poi,StrandIndexType nStrands,RowIndexType rowIdx,pgsTypes::StrandType strandType ) const = 0;
   virtual std::vector<StrandIndexType> GetStrandsInRow(const pgsPointOfInterest& poi,StrandIndexType nStrands,RowIndexType rowIdx, pgsTypes::StrandType strandType ) const = 0;

   // Section locations measured from left->right end of girder, and are sorted from left end to right
   virtual Float64 GetDebondSection(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,SectionIndexType sectionIdx,pgsTypes::StrandType strandType) const = 0;
   virtual SectionIndexType GetNumDebondSections(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,pgsTypes::StrandType strandType) const = 0;
   virtual StrandIndexType GetNumDebondedStrandsAtSection(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,SectionIndexType sectionIdx,pgsTypes::StrandType strandType) const = 0;
   virtual StrandIndexType GetNumBondedStrandsAtSection(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,SectionIndexType sectionIdx,pgsTypes::StrandType strandType) const = 0;
   virtual std::vector<StrandIndexType> GetDebondedStrandsAtSection(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,SectionIndexType sectionIdx,pgsTypes::StrandType strandType) const = 0;

   virtual bool CanDebondStrands(const CSegmentKey& segmentKey,pgsTypes::StrandType strandType) const = 0; // can debond any of the strands?
   virtual bool CanDebondStrands(LPCTSTR strGirderName,pgsTypes::StrandType strandType) const = 0; // can debond any of the strands?
   // returns long array of the same length as GetStrandPositions. 0==not debondable
   virtual std::vector<bool> ListDebondableStrands(const CSegmentKey& segmentKey,const ConfigStrandFillVector& rFillArray,pgsTypes::StrandType strandType) const = 0;
   virtual std::vector<bool> ListDebondableStrands(LPCTSTR strGirderName,const ConfigStrandFillVector& rFillArray,pgsTypes::StrandType strandType) const = 0; 

   // Returns the indices of rows that have debonding
   virtual std::vector<RowIndexType> GetRowsWithDebonding(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig = nullptr) const = 0;

   // Returns the number of different debond configurations in a row
   virtual IndexType GetDebondConfigurationCountByRow(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType, RowIndexType rowIdx, const GDRCONFIG* pConfig = nullptr) const = 0;

   // Returns the debond strand configuration. Xstart is location from left end of girder where the strand gets bonded
   // Lstrand is the length of the bonded strands, and nStrands is the number of debonded strands for
   // this configuration
   virtual void GetDebondConfigurationByRow(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType, RowIndexType rowIdx, IndexType configIdx, const GDRCONFIG* pConfig, Float64* pXstart, Float64* pLstrand, Float64* pCgX, Float64* pCgY, StrandIndexType* pnStrands) const = 0;

   // Returns a vector of rectangular regions representing web width projections within which strands must be bonded per LRFD 9th Edition, 5.9.4.3.3, Items I and J.
   // If LRFD 5.9.4.3.3 Item I applies (Single web, flange section, eg. I-Beam), the fraction of debonded strands is stored in pFraDebonded and the bottom flange to web width ratio is stored in pBottomFlangeToWebWidthRatio, otherwise
   // these parameters are invalid
   // Strands must be completely within the region for the "most be bonded" requirement to apply
   virtual std::vector<WBFL::Geometry::Rect2d> GetWebWidthProjectionsForDebonding(const CSegmentKey& segmentKey, pgsTypes::MemberEndType endType,Float64* pFraDebonded,Float64* pBottomFlangeToWebWidthRatio) const = 0;
   virtual std::vector<WBFL::Geometry::Rect2d> GetWebWidthProjectionsForDebonding(const pgsPointOfInterest& poi, bool bAlwaysReturnWebRegions, Float64* pFraDebonded, Float64* pBottomFlangeToWebWidthRatio) const = 0;

   virtual std::vector<WBFL::Geometry::Rect2d> GetWebWidthProjections(const pgsPointOfInterest& poi) const = 0;

   // Functions to compute harped strand offsets based on available measurement types
   // Absolute offset is distance that raw strand grid locations are to be moved.
   // rHarpedFillArray is same as StrandFill in PRESTRESSCONFIG
   virtual Float64 ComputeAbsoluteHarpedOffsetEnd(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 offset) const = 0;
   virtual Float64 ComputeAbsoluteHarpedOffsetEnd(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType, Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 offset) const = 0;
   virtual Float64 ComputeHarpedOffsetFromAbsoluteEnd(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 absoluteOffset) const = 0;
   virtual Float64 ComputeHarpedOffsetFromAbsoluteEnd(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType, Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 absoluteOffset) const = 0;
   virtual Float64 ComputeAbsoluteHarpedOffsetHp(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 offset) const = 0;
   virtual Float64 ComputeAbsoluteHarpedOffsetHp(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType, Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 offset) const = 0;
   virtual Float64 ComputeHarpedOffsetFromAbsoluteHp(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 absoluteOffset) const = 0;
   virtual Float64 ComputeHarpedOffsetFromAbsoluteHp(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType, Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 absoluteOffset) const = 0;
   virtual void ComputeValidHarpedOffsetForMeasurementTypeEnd(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64* lowRange, Float64* highRange) const = 0;
   virtual void ComputeValidHarpedOffsetForMeasurementTypeEnd(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType, Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64* lowRange, Float64* highRange) const = 0;
   virtual void ComputeValidHarpedOffsetForMeasurementTypeHp(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64* lowRange, Float64* highRange) const = 0;
   virtual void ComputeValidHarpedOffsetForMeasurementTypeHp(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType, Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64* lowRange, Float64* highRange) const = 0;
   virtual Float64 ConvertHarpedOffsetEnd(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType fromMeasurementType, Float64 offset, HarpedStrandOffsetType toMeasurementType) const = 0;
   virtual Float64 ConvertHarpedOffsetEnd(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType, Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType fromMeasurementType, Float64 offset, HarpedStrandOffsetType toMeasurementType) const = 0;
   virtual Float64 ConvertHarpedOffsetHp(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType fromMeasurementType, Float64 offset, HarpedStrandOffsetType toMeasurementType) const = 0;
   virtual Float64 ConvertHarpedOffsetHp(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType, Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType fromMeasurementType, Float64 offset, HarpedStrandOffsetType toMeasurementType) const = 0;

   virtual pgsTypes::TTSUsage GetTemporaryStrandUsage(const CSegmentKey& segmentKey,const GDRCONFIG* pConfig = nullptr) const = 0;

   // Resolves the harp point location provided in pSegment to harp point locations in Segment Coordinates
   // if pStrands is nullptr, strand data is taken from pSegment, otherwise from pStrand
   virtual void ResolveHarpPointLocations(const CPrecastSegmentData* pSegment, const CStrandData* pStrands, std::array<Float64, 4>& Xhp) const = 0;

   // For row or individual strand based input, resolves the strand elevation values to Girder Section Coordinates
   // if pStrands is nullptr, strand data is taken from pSegment, otherwise from pStrand
   virtual void ResolveStrandRowElevations(const CPrecastSegmentData* pSegment, const CStrandData* pStrands, const CStrandRow& strandRow, std::array<Float64, 4>& Xhp, std::array<Float64, 4>& Y) const = 0;
};

/*****************************************************************************
INTERFACE
   ISectionProperties

   Interface for obtaining section properties.

DESCRIPTION
   Interface for obtaining section properties.
****************************************************************************/

/// @brief A section of a girder and its properties
///
/// If the concrete isn't there yet, or can't carry load, there isn't a section and all properties are zero.
struct SectProp
{
   std::shared_ptr<const WBFL::Geometry::Section> Section; ///< in girder section coordinates. nullptr if there isn't a section.
   std::shared_ptr<const WBFL::GenericBridge::GirderSection> Girder; ///< the girder, in girder section coordinates. nullptr if there isn't a section, for the deck alone, and if the top of the girder is clipped.
   IndexType GirderShapeIndex{ INVALID_INDEX }; ///< the component of the section that is the girder
   IndexType SlabShapeIndex{ INVALID_INDEX }; ///< the component of the section that is the slab

   Float64 dx{ -99999 }; ///< moves the section to bridge section coordinates
   Float64 dy{ -99999 }; ///< moves the section to bridge section coordinates

   WBFL::Geometry::ElasticProperties ElasticProps; ///< EA, EI, etc
   WBFL::Geometry::ShapeProperties ShapeProps; ///< area, moments of inertia, etc, transformed to the material of the girder. For the deck alone, to the material of the deck.

   Float64 YtopGirder{ 0 }; ///< from the centroid to the top of the girder
   Float64 Perimeter{ 0 }; ///< of the girder without the deck
   Float64 Qslab{ 0 }; ///< first moment of area of the slab
   Float64 AcBottomHalf{ 0 }; ///< for LRFD Fig 5.7.3.4.2-3 (pre2017: 5.8.3.4.2-3)
   Float64 AcTopHalf{ 0 }; ///< for LRFD Fig 5.7.3.4.2-3 (pre2017: 5.8.3.4.2-3)

   mutable std::map<Float64, Float64> Q; ///< first moments of area that are already calculated, by elevation
};


// {28D53414-E8FD-4b53-A9B7-B395EB1E11E7}
DEFINE_GUID(IID_ISectionProperties, 
0x28d53414, 0xe8fd, 0x4b53, 0xa9, 0xb7, 0xb3, 0x95, 0xeb, 0x1e, 0x11, 0xe7);
class ISectionProperties
{
public:

   virtual const SectProp& GetSectionProperties(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::SectionPropertyType sectPropType) const = 0;

   // returns the current section properties mode
   virtual pgsTypes::SectionPropertyMode GetSectionPropertiesMode() const = 0;

   // returns how haunch is varied when computing section properties
   virtual pgsTypes::HaunchAnalysisSectionPropertiesType GetHaunchAnalysisSectionPropertiesType() const = 0;

   // Returns the stress points for a section. Before the segment is erected, sections with biaxial bending have more than one stress point at the top and bottom of the girder
   virtual std::vector<WBFL::Geometry::Point2d> GetStressPoints(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig = nullptr) const = 0;

   // Get the stress coefficients at the controlling stress point for the specified location. The controlling stress point is the one with the most extreme
   // stress coefficient for vertical bending (Cbx). Stress checks before erection evaluate every stress point (see the overload below)
   // f = Ca*Axial + Cbx*Mx + Cby*My
   virtual void GetStressCoefficients(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig, Float64* pCa, Float64 *pCbx,Float64* pCby) const = 0;
   virtual void GetStressCoefficients(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::SectionPropertyType spType, pgsTypes::StressLocation location, const GDRCONFIG* pConfig, Float64* pCa, Float64* pCbx, Float64* pCby) const = 0;

   // Get the stress coefficients at a specific stress point. stressPointIdx is an index into the container returned by GetStressPoints.
   // Before the segment is erected, sections with biaxial bending have more than one stress point at the top and bottom of the girder.
   // Otherwise there is only one stress point and stressPointIdx must be 0.
   virtual void GetStressCoefficients(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::SectionPropertyType spType, pgsTypes::StressLocation location, const GDRCONFIG* pConfig, IndexType stressPointIdx, Float64* pCa, Float64* pCbx, Float64* pCby) const = 0;

   // Returns section properties for the specified interval. Section properties
   // are based on the section properties model defined in the project criteria
   virtual Float64 GetHg(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetAg(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual WBFL::Geometry::Point2d GetCentroid(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetIxx(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetIyy(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetIxy(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetXleft(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetXright(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetY(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetS(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig = nullptr) const = 0;
   // Kern of the section, measured from its centroid. Prestressing at Kb below the centroid causes zero stress at the top, at Kt above the centroid zero stress at the
   // bottom of the girder. The top is the top of the girder. It is the top of the composite deck if tendons are stressed after the deck is composite.
   virtual Float64 GetKt(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetKb(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetEIx(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const = 0;

   // Returns section properties for the specified interval. Section properties
   // are based on the specified section property type
   virtual Float64 GetHg(pgsTypes::SectionPropertyType spType,IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetAg(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual WBFL::Geometry::Point2d GetCentroid(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetIxx(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetIyy(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetIxy(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetXleft(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetXright(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetY(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetS(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetKt(pgsTypes::SectionPropertyType spType,IntervalIndexType intervalIdx,const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetKb(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetEIx(pgsTypes::SectionPropertyType spType,IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const = 0;

   // Net girder properties
   virtual Float64 GetNetAg(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetNetIxx(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetNetIyy(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetNetIxy(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetNetYbg(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetNetYtg(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const = 0;

   // Net deck properties
   virtual Float64 GetNetAd(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetNetId(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetNetYbd(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetNetYtd(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const = 0;


   virtual Float64 GetQSlab(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetQ(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, Float64 Yclip) const = 0;
   virtual Float64 GetQ(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, Float64 Yclip) const = 0;
   virtual Float64 GetAcBottomHalf(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0; // for Fig. 5.7.3.4.2-3
   virtual Float64 GetAcTopHalf(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const = 0; // for Fig. 5.7.3.4.2-3

   virtual Float64 GetEffectiveFlangeWidth(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetTributaryFlangeWidth(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetTributaryFlangeWidthEx(const pgsPointOfInterest& poi, Float64* pLftFw, Float64* pRgtFw) const = 0;

   virtual Float64 GetEffectiveDeckArea(const pgsPointOfInterest& poi) const = 0; // deck area based on effective flange width
   virtual Float64 GetTributaryDeckArea(const pgsPointOfInterest& poi) const = 0; // deck area based on tributary width
   virtual Float64 GetGrossDeckArea(const pgsPointOfInterest& poi) const = 0;     // same as tributary deck area, except gross slab depth is used
   // Depth of haunch for given haunch type. For parabolic case, assumes a parabolic variation and includes roadway effect and assumed excess camber at mid-span
   virtual Float64 GetStructuralHaunchDepth(const pgsPointOfInterest& poi,pgsTypes::HaunchAnalysisSectionPropertiesType haunchAType) const = 0;

   // Reporting
   virtual void ReportEffectiveFlangeWidth(const CGirderKey& girderKey,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const = 0;

   // Volume and surface area
   virtual Float64 GetPerimeter(const pgsPointOfInterest& poi) const = 0;
   virtual void GetSegmentVolumeAndSurfaceArea(const CSegmentKey& segmentKey, Float64* pVolume, Float64* pSurfaceArea, int surfaceAreaType = INCLUDE_HALF_INTERIOR_SURFACE_AREA) const = 0;
   virtual void GetClosureJointVolumeAndSurfaceArea(const CClosureKey& closureKey, Float64* pVolume, Float64* pSurfaceArea) const = 0;
   virtual void GetDeckVolumeAndSurfaceArea(Float64* pVolume, Float64* pSurfaceArea) const  = 0;

   // Bending stiffness of entire bridge section - for deflection calculation
   // Crowns, slopes, and slab haunches are ignored.
   // Xb is measured in Bridge Line Coordinates
   virtual void GetBridgeStiffness(Float64 Xb, Float64* pEIxx, Float64* pEIyy, Float64* pEIxy) const = 0;
   virtual Float64 GetBridgeEIxx(Float64 Xb) const = 0;
   virtual Float64 GetBridgeEIyy(Float64 Xb) const = 0;
   virtual Float64 GetBridgeEIxy(Float64 Xb) const = 0;


   virtual Float64 GetSegmentWeightPerLength(const CSegmentKey& segmentKey) const = 0;
   virtual Float64 GetSegmentWeight(const CSegmentKey& segmentKey) const = 0;

   virtual Float64 GetSegmentHeightAtPier(const CSegmentKey& segmentKey,PierIndexType pierIdx) const = 0;
   virtual Float64 GetSegmentHeightAtTemporarySupport(const CSegmentKey& segmentKey,SupportIndexType tsIdx) const = 0;

   // Returns the height of the segment at Xs based on the specified parameters
   virtual Float64 GetSegmentHeight(const CPrecastSegmentData* pSegment, Float64 Xs) const = 0;

   /// Returns true if the specified section provides structural resistance during the specified analysis interval
   virtual bool IsStructuralSection(const pgsPointOfInterest& poi, IntervalIndexType intervalIdx) const = 0;
};

/*****************************************************************************
INTERFACE
   IShapes

DESCRIPTION
   The method on this interface return a geometric shape object for
   the gross (outline) shape of a bridge component. These shapes are usually
   used for making images and graphical displays. Shapes are located
   in the Bridge Section Coordinate system.
*****************************************************************************/
// {B0BFEC24-7355-46d7-B552-5A177BB20EEE}
DEFINE_GUID(IID_IShapes, 
0xb0bfec24, 0x7355, 0x46d7, 0xb5, 0x52, 0x5a, 0x17, 0x7b, 0xb2, 0xe, 0xee);
class IShapes
{
public:
   // returns the raw shape of the segment. Indices are locations for main girder shape and slab in the composite shape
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetSegmentShape(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bOrient,pgsTypes::SectionCoordinateType coordinateType, IndexType* pGirderIndex=nullptr, IndexType* pSlabIndex=nullptr) const = 0;

   /// @brief Creates the shape of the segment, with the deck if it is composite. Voids and the other components of the section are cut out of it.
   /// @return the shape. nullptr if there isn't concrete at this location yet.
   virtual std::unique_ptr<WBFL::Geometry::Shape> CreateSegmentShape(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::SectionCoordinateType coordinateType) const = 0;

   /// @brief Creates the section of a segment with input that can be a proposed change, such as in a dialog. The section is in girder section coordinates.
   /// @return nullptr if the segment can't be modeled with this input. The reason is in the log.
   virtual std::unique_ptr<WBFL::GenericBridge::GirderSection> CreateSegmentSection(const CPrecastSegmentData& segment, Float64 Xs, pgsTypes::SectionBias sectionBias) const = 0;

   // returns the shape of the segment with any section removal (such as clipping for sacrificial depth)
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetSegmentSectionShape(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bOrient, pgsTypes::SectionCoordinateType csType, IndexType* pGirderIndex=nullptr, IndexType* pSlabIndex=nullptr) const = 0;

   virtual std::shared_ptr<WBFL::Geometry::Shape> GetSlabShape(Float64 station,const std::optional<WBFL::COGO::Direction>& direction,bool bIncludeHaunch) const = 0;
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetLeftTrafficBarrierShape(Float64 station,const std::optional<WBFL::COGO::Direction>& direction) const = 0;
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetRightTrafficBarrierShape(Float64 station,const std::optional<WBFL::COGO::Direction>& direction) const = 0;
   virtual std::pair<std::shared_ptr<WBFL::Geometry::Shape>,std::shared_ptr<WBFL::Geometry::Shape>> GetJointShapes(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bOrient, pgsTypes::SectionCoordinateType coordinateType) const = 0;

   // get the slab shape at the given location including haunch parts
   // if bFollowMatingSurfaceProfile is true, the bottom of the haunch will follow the mating surface profile
   // regardless of haunchDepth
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetSlabAnalysisShape(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,Float64 haunchDepth,bool bFollowMatingSurfaceProfile) const = 0;

   // Returns the shape of the deck slab with the haunches left out, in the same coordinates as GetSlabShape. Between the girders,
   // the bottom of the slab is the gross depth below the top of the deck. The overhang soffit ends at the outer top corner of the
   // exterior girders and the bottom of the slab goes from there to the inner fillet of the girder. The shape has the same points
   // at every station, even where the station is beyond the ends of the girders, so the shapes at a series of stations can be
   // joined into a solid. The haunch shapes (GetHaunchShape) fill the space between this shape and the girders.
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetSlabShapeWithoutHaunches(Float64 station,const std::optional<WBFL::COGO::Direction>& direction) const = 0;

   // Returns the shape of the haunch over a mating surface of a segment (see IGirder::GetMatingSurfaceCount) in a section normal
   // to the segment at Xs. X is measured from the CL of the segment, normal to the segment, positive to the right looking from
   // the start to the end of the segment. Y is elevation.
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetHaunchShape(const CSegmentKey& segmentKey,Float64 Xs,MatingSurfaceIndexType msIdx) const = 0;
};

/*****************************************************************************
INTERFACE
   IBarriers

   Interface for obtaining information barriers on the bridge

DESCRIPTION
   Interface for obtaining information barriers on the bridge
*****************************************************************************/
// {8EAC1B80-43B6-450b-B73C-4F55FC8681F6}
DEFINE_GUID(IID_IBarriers, 
0x8eac1b80, 0x43b6, 0x450b, 0xb7, 0x3c, 0x4f, 0x55, 0xfc, 0x86, 0x81, 0xf6);
class IBarriers
{
public:
   // Traffic Barrier Properties
   virtual Float64 GetAtb(pgsTypes::TrafficBarrierOrientation orientation) const = 0;
   virtual Float64 GetItb(pgsTypes::TrafficBarrierOrientation orientation) const = 0;
   virtual Float64 GetYbtb(pgsTypes::TrafficBarrierOrientation orientation) const = 0;
   virtual Float64 GetInterfaceWidth(pgsTypes::TrafficBarrierOrientation orientation) const = 0;
   virtual Float64 GetExteriorBarrierWeight(pgsTypes::TrafficBarrierOrientation orientation) const = 0;
   virtual Float64 GetExteriorBarrierCgToDeckEdge(pgsTypes::TrafficBarrierOrientation orientation) const = 0;

   virtual bool HasInteriorBarrier(pgsTypes::TrafficBarrierOrientation orientation) const = 0;
   virtual Float64 GetInteriorBarrierWeight(pgsTypes::TrafficBarrierOrientation orientation) const = 0;
   virtual Float64 GetInteriorBarrierCgToDeckEdge(pgsTypes::TrafficBarrierOrientation orientation) const = 0;


   virtual pgsTypes::TrafficBarrierOrientation GetNearestBarrier(const CSegmentKey& segmentKey) const = 0;

   // Distance from nearest edge of deck to edges of sidewalk for Dead load and Pedestrian load
   virtual void GetSidewalkDeadLoadEdges(pgsTypes::TrafficBarrierOrientation orientation, Float64* pintEdge, Float64* pextEdge) const = 0;
   virtual void GetSidewalkPedLoadEdges(pgsTypes::TrafficBarrierOrientation orientation, Float64* pintEdge, Float64* pextEdge) const = 0;

   virtual Float64 GetSidewalkWeight(pgsTypes::TrafficBarrierOrientation orientation) const = 0;
   virtual bool HasSidewalk(pgsTypes::TrafficBarrierOrientation orientation) const = 0;
};

/*****************************************************************************
INTERFACE
   IUserDefinedLoads

   Interface to get processed User Defined Loads.

DESCRIPTION
   Interface to get processed User Defined Load information
*****************************************************************************/
// {B5BC8CBA-352D-4660-95AE-C8D43D5176A8}
DEFINE_GUID(IID_IUserDefinedLoads, 
0xb5bc8cba, 0x352d, 0x4660, 0x95, 0xae, 0xc8, 0xd4, 0x3d, 0x51, 0x76, 0xa8);
class IUserDefinedLoads
{
public:
   enum UserDefinedLoadCase {userDC, userDW, userLL_IM};

   // structs to define loads. locations are in system units (no fractional)
   struct UserPointLoad
   {
      UserDefinedLoadCase m_LoadCase;
      bool                m_bLoadOnStartCantilever; // if true, the load is on the start cantilever of the span
      bool                m_bLoadOnEndCantilever; // if true, the load is on the end cantilever of the span
      // if neither are true, load is in the main span
      Float64             m_Location; // from the left end of the firs segment in the girder
      Float64             m_Magnitude;
      std::_tstring       m_Description;
   };

   // distributed loads always in general trapezoidal form
   struct UserDistributedLoad  
   {
      UserDefinedLoadCase m_LoadCase;
      Float64             m_StartLocation; // from left support
      Float64             m_EndLocation; // from left support
      Float64             m_WStart;
      Float64             m_WEnd;
      std::_tstring       m_Description;
   };

   // moment and point loads are the same, except for the interpretation of Magnitude
   typedef UserPointLoad UserMomentLoad;

   // returns true if user defined loads exist in any interval
   virtual bool DoUserLoadsExist(const CSpanKey& spanKey) const = 0;
   virtual bool DoUserLoadsExist(const CGirderKey& girderKey) const = 0;
   virtual bool DoUserLoadsExist(const CSpanKey& spanKey,UserDefinedLoadCase loadCase) const = 0;
   virtual bool DoUserLoadsExist(const CGirderKey& girderKey,UserDefinedLoadCase loadCase) const = 0;

   // returns true if user defined loads exist in the specified interval
   virtual bool DoUserLoadsExist(const CSpanKey& spanKey,IntervalIndexType intervalIdx) const = 0;
   virtual bool DoUserLoadsExist(const CGirderKey& girderKey,IntervalIndexType intervalIdx) const = 0;
   virtual bool DoUserLoadsExist(const CSpanKey& spanKey,IntervalIndexType intervalIdx,UserDefinedLoadCase loadCase) const = 0;
   virtual bool DoUserLoadsExist(const CGirderKey& girderKey,IntervalIndexType intervalIdx,UserDefinedLoadCase loadCase) const = 0;

   // returns true if user defined loads exist in the specified range of intervals
   virtual bool DoUserLoadsExist(const CSpanKey& spanKey,IntervalIndexType firstIntervalIdx,IntervalIndexType lastIntervalIdx) const = 0;
   virtual bool DoUserLoadsExist(const CGirderKey& girderKey,IntervalIndexType firstIntervalIdx,IntervalIndexType lastIntervalIdx) const = 0;
   virtual bool DoUserLoadsExist(const CSpanKey& spanKey,IntervalIndexType firstIntervalIdx,IntervalIndexType lastIntervalIdx,UserDefinedLoadCase loadCase) const = 0;
   virtual bool DoUserLoadsExist(const CGirderKey& girderKey,IntervalIndexType firstIntervalIdx,IntervalIndexType lastIntervalIdx,UserDefinedLoadCase loadCase) const = 0;

   virtual const std::vector<UserPointLoad>* GetPointLoads(IntervalIndexType intervalIdx, const CSpanKey& spanKey) const = 0;
   virtual const std::vector<UserDistributedLoad>* GetDistributedLoads(IntervalIndexType intervalIdx, const CSpanKey& spanKey) const = 0;
   virtual const std::vector<UserMomentLoad>* GetMomentLoads(IntervalIndexType intervalIdx, const CSpanKey& spanKey) const = 0;

   virtual const std::vector<IntervalIndexType> GetUserDefinedLoadIntervals(const CGirderKey& girderKey) const = 0;
};


/*****************************************************************************
INTERFACE
   ITempSupport

   Interface for obtaining information about temporary supports

DESCRIPTION
   Interface for obtaining information about temporary supports
*****************************************************************************/
// {A6722C82-2796-4a4b-999E-E34C6F1A2FEE}
DEFINE_GUID(IID_ITempSupport, 
0xa6722c82, 0x2796, 0x4a4b, 0x99, 0x9e, 0xe3, 0x4c, 0x6f, 0x1a, 0x2f, 0xee);

class ITempSupport
{
public:
   virtual PierPoints GetControlPoints(SupportIndexType tsIdx,pgsTypes::PlanCoordinateType pcType) const = 0;
   virtual WBFL::COGO::Direction GetDirection(SupportIndexType tsIdx) const = 0;
   virtual WBFL::COGO::Angle GetSkew(SupportIndexType tsIdx) const = 0;
   virtual std::vector<SupportIndexType> GetTemporarySupports(GroupIndexType grpIdx) const = 0;
   virtual std::vector<TEMPORARYSUPPORTELEVATIONDETAILS> GetElevationDetails(SupportIndexType tsIdx,GirderIndexType gdrIndex) const = 0;
};

/*****************************************************************************
INTERFACE
   IGirder
DESCRIPTION
   Interface for obtaining information about girder segments
*****************************************************************************/
// {7B03736C-E8AD-49b9-BF5C-D5F6E61B50D5}
DEFINE_GUID(IID_IGirder, 
0x7b03736c, 0xe8ad, 0x49b9, 0xbf, 0x5c, 0xd5, 0xf6, 0xe6, 0x1b, 0x50, 0xd5);
class IGirder
{
public:
   /// @brief The girder at a point of interest, in girder section coordinates. The top isn't worn.
   virtual std::shared_ptr<const WBFL::GenericBridge::GirderSection> GetGirderSection(const pgsPointOfInterest& poi) const = 0;

   // Returns true if the segment is prismatic in the specified interval
   virtual bool    IsPrismatic(IntervalIndexType intervalIdx,const CSegmentKey& segmentKey) const = 0;

   // Returns true if the longitudinal shape of the segment is symmetric about its mid-point
   virtual bool IsSymmetricSegment(const CSegmentKey& segmentKey) const = 0;

   // Returns true if the girder is symmetric in the specified interval. Symmetry is defined
   // as the left end and right end of the girder is the same (same debonding, symmetric harp points, etc)
   virtual bool    IsSymmetric(IntervalIndexType intervalIdx,const CGirderKey& girderKey) const = 0; 

   // Returns the number of mating surfaces
   virtual MatingSurfaceIndexType  GetMatingSurfaceCount(const CGirderKey& girderKey) const = 0;

   // Location of mating surface, measured from the CL girder. < 0 if left of CL.
   // if bGirderOnly is false, structural longitudinal joints are considered as part of the mating surface
   virtual Float64 GetMatingSurfaceLocation(const pgsPointOfInterest& poi,MatingSurfaceIndexType msIdx, bool bGirderOnly=false) const = 0;

   // Returns the width of a mating surface
   // if bGirderOnly is false, structural longitudinal joints are considered as part of the mating surface
   virtual Float64 GetMatingSurfaceWidth(const pgsPointOfInterest& poi,MatingSurfaceIndexType msIdx, bool bGirderOnly = false) const = 0;

   // Gets the mating surface profile. Returns true if successful. Can return false or a nullptr container if a mating surface profile is not available
   // if bGirderOnly is false, structural longitudinal joints are considered as part of the mating surface
   virtual std::optional<std::vector<WBFL::Geometry::Point2d>> GetMatingSurfaceProfile(const pgsPointOfInterest& poi, MatingSurfaceIndexType msIdx, bool bGirderOnly) const = 0;

   // Returns the number of top flanges
   virtual FlangeIndexType GetTopFlangeCount(const CGirderKey& girderKey) const = 0;

   // Returns the location of the center of a top flange measured from the CL girder. < 0 if left of CL.
   virtual Float64 GetTopFlangeLocation(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const = 0;

   // Returns the width of a top flange
   virtual Float64 GetTopFlangeWidth(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const = 0;

   // Returns the total top flange width by summing with width of all the mating surfaces
   virtual Float64 GetTopFlangeWidth(const pgsPointOfInterest& poi) const = 0;

   // Returns the overall top width of a girder (for U-beam, this would be out-to-out width at top of girder)
   // If pLeft and pRight are not nullptr, the left and right dimensions that make up the overall width are provided
   // This is meaningful if a section is asymmetric. If not asymmetric section, left and right is taken to be half the width
   virtual Float64 GetTopWidth(const pgsPointOfInterest& poi,Float64* pLeft=nullptr,Float64* pRight=nullptr) const = 0;

   // Returns the thickness of a top flange
   virtual Float64 GetTopFlangeThickness(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const = 0;

   // Returns the spacing between the centers of top flanges
   virtual Float64 GetTopFlangeSpacing(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const = 0;

   // Returns true if the top flange can be longitudinally thickened
   virtual bool CanTopFlangeBeLongitudinallyThickened(const CSegmentKey& segmentKey) const = 0;

   // Returns the top flange thickening type
   virtual pgsTypes::TopFlangeThickeningType GetTopFlangeThickeningType(const CSegmentKey& segmentKey) const = 0;

   // Returns the top flange thickening parameter
   virtual Float64 GetTopFlangeThickening(const CSegmentKey& segmentKey) const = 0;

   // Returns the thickening of the top flange. Positive values means the top flange is thicker at this
   // poi then it is at the start of the segment.
   virtual Float64 GetTopFlangeThickening(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetTopFlangeThickening(const CSegmentKey& segmentKey,Float64 Xpoi) const = 0;

   // Returns the top flange thickening for the provided segment
   virtual Float64 GetTopFlangeThickening(const CPrecastSegmentData* pSegment, Float64 Xs) const = 0;

   // Returns true if the segment's beam factory supports web thickening and a non-zero width is configured
   virtual bool CanWebBeThickened(const CSegmentKey& segmentKey) const = 0;

   // Returns the extra web width (per face) at the given poi due to web thickening at an interior pier
   virtual Float64 GetWebThickening(const pgsPointOfInterest& poi) const = 0;
   virtual Float64 GetWebThickening(const CSegmentKey& segmentKey, Float64 Xpoi, pgsTypes::SectionBias sectionBias) const = 0;

   // Returns the number of bottom flanges
   virtual FlangeIndexType GetBottomFlangeCount(const CGirderKey& girderKey) const = 0;

   // Returns the location of the center of a bottom flange measured from the CL girder. < 0 if left of CL.
   virtual Float64 GetBottomFlangeLocation(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const = 0;

   // Returns the width of a bottom flange
   virtual Float64 GetBottomFlangeWidth(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const = 0;

   // Returns the width of all the bottom flanges summed together
   virtual Float64 GetBottomFlangeWidth(const pgsPointOfInterest& poi) const = 0;

   // Returns the total width of the bottom of a girder
   virtual Float64 GetBottomWidth(const pgsPointOfInterest& poi, Float64* pLeft=nullptr, Float64* pRight=nullptr) const = 0;

   // Returns the thickness of a top flange
   virtual Float64 GetBottomFlangeThickness(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const = 0;

   // Returns the spacing between the centers of bottom flanges
   virtual Float64 GetBottomFlangeSpacing(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const = 0;

   // Returns the minimum web width
   virtual Float64 GetMinWebWidth(const pgsPointOfInterest& poi) const = 0;

   // Returns the web thickness at the level of the specified duct
   virtual Float64 GetWebThicknessAtDuct(const pgsPointOfInterest& poi,DuctIndexType ductIdx) const = 0;

   // Returns the minimum top flange thickness
   virtual Float64 GetMinTopFlangeThickness(const pgsPointOfInterest& poi) const = 0;

   // Returns the minimum bottom flange thickness
   virtual Float64 GetMinBottomFlangeThickness(const pgsPointOfInterest& poi) const = 0;

   // Returns the height of the basic (non-composite) girder at the specified POI.
   // Interval isn't taken into account so you always get a value.
   virtual Float64 GetHeight(const pgsPointOfInterest& poi) const = 0;

   // Returns the shear width (bv for vertical shear calculations)
   virtual Float64 GetShearWidth(const pgsPointOfInterest& poi) const = 0;

   // Returns the width used for horizontal interface shear calculations (acv for horizontal shear)
   virtual Float64 GetShearInterfaceWidth(const pgsPointOfInterest& poi) const = 0;
   virtual InterfaceShearWidthDetails GetInterfaceShearWidthDetails(const pgsPointOfInterest& poi) const = 0;

   // Returns the number of webs
   virtual WebIndexType GetWebCount(const CGirderKey& girderKey) const = 0;

   // Returns the location of the CL web as an offset from the CL beam
	virtual Float64 GetWebLocation(const pgsPointOfInterest& poi,WebIndexType webIdx) const = 0;

   // Returns the spacing between CL webs
	virtual Float64 GetWebSpacing(const pgsPointOfInterest& poi,WebIndexType spaceIdx) const = 0;

   // Returns the thickness of the web (average thickness for tapered webs... see IBeams)
   virtual Float64 GetWebThickness(const pgsPointOfInterest& poi,WebIndexType webIdx) const = 0;

   // Returns the horizontal distance from the CL Girder to the CL of the exterior web
   virtual Float64 GetCL2ExteriorWebDistance(const pgsPointOfInterest& poi) const = 0;

   // Returns the web width (bw for moment capacity calculations)
   virtual Float64 GetWebWidth(const pgsPointOfInterest& poi) const = 0;

   // Gets key segment points
   // pntPier1/2 - point where the CL segment intersects the CL Pier
   // pntBrg1/2 - point where the CL segment intersects the CL Bearing
   // pntEnd1/2 - location of the ends of the segments, on the CL Segment
   // 1 = start of segment
   // 2 = end of segment
   virtual SegmentEndPoints GetSegmentEndPoints(const CSegmentKey& segmentKey,pgsTypes::PlanCoordinateType pcType) const = 0;

   // Returns the four plan view points that define the outline of a segment
   virtual SegmentPlanPoints GetSegmentPlanPoints(const CSegmentKey& segmentKey, pgsTypes::PlanCoordinateType pcType) const = 0;

   // Returns the orientation of the girder, as a slope
   // An orientation of 0 means the girder is plumb
   // Positive values means the Y axis of the girder is rotated CCW (the right side is higher, looking ahead on station)
   virtual Float64 GetOrientation(const CSegmentKey& segmentKey) const = 0;

   // Internally, the girder line work point is always located at top CL girder. However, the UI allows other locations
   // such as the bottom of the girder. To accommodate for this we shift the work point (layout line) a distance equal to
   // the orientation * (depth from top of girder to work point) when the bridge geometry is set out. 
   // This function returns that shift offset distance.
   virtual Float64 GetWorkPointShiftOffset(const CSegmentKey& segmentKey) const = 0;

   // Returns the transverse slope of the girder top flange
   virtual Float64 GetTransverseTopFlangeSlope(const CSegmentKey& segmentKey) const = 0;

   // Top Girder Reference Chord is a straight line that intersections the top of deck at the CL Brg at start and end of girder
   virtual Float64 GetProfileChordElevation(const pgsPointOfInterest& poi) const = 0;

   // Returns the elevation along the top of girder chord (straight line along the top of the girder)
   virtual Float64 GetTopGirderChordElevation(const pgsPointOfInterest& poi) const = 0;

   // Returns the elevation along the top of girder chord defined by the provided "A" dimension values (straight line along the top of the girder)
   virtual Float64 GetTopGirderChordElevation(const pgsPointOfInterest& poi, Float64 Astart, Float64 Aend) const = 0;

   // Returns the height of the splitting zone 
   virtual Float64 GetSplittingZoneHeight(const pgsPointOfInterest& poi) const = 0;

   // Returns the direction fo the splitting zone
   virtual pgsTypes::SplittingDirection GetSplittingDirection(const CGirderKey& girderKey) const = 0;


   // Returns true if the girder has shear keys for the provided spacing type
   virtual bool HasShearKey(const CGirderKey& girderKey,pgsTypes::SupportedBeamSpacing spacingType) const = 0;

   // Area of shear key. uniform portion assumes no joint, section is per joint spacing.
   virtual void GetShearKeyAreas(const CGirderKey& girderKey,pgsTypes::SupportedBeamSpacing spacingType,Float64* uniformArea, Float64* areaPerJoint) const = 0;

   // Returns true if the girders are connected with structural longitudinal joints
   virtual bool HasStructuralLongitudinalJoints() const = 0;

   // Returns the width of the structural joints
   virtual Float64 GetStructuralLongitudinalJointWidth(const pgsPointOfInterest& poi) const = 0;
   virtual void GetStructuralLongitudinalJointWidth(const pgsPointOfInterest& poi, Float64* pLeft, Float64* pRight) const = 0;

   // Returns a plan view polygon shape of the segment
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetSegmentPlan(const CSegmentKey& segmentKey) const = 0;

   // Returns the shape of the segment profile. If bIncludeClosure is true, the segment shape
   // includes its projection into the closure joint. Y=0 is at the top of the segment
   // X values are in Girder Path Coordinates.
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetSegmentProfile(const CSegmentKey& segmentKey,bool bIncludeClosure) const = 0;

   // Returns the shape of a the segment profile for a segment within the provided girder. If bIncludeClosure is
   // true, the segment shape includes its projection into the closure joint. Y=0 is at the top of the segment
   // X values are in Girder Path Coordinates.
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetSegmentProfile(const CSegmentKey& segmentKey,const CSplicedGirderData* pSplicedGirder,bool bIncludeClosure) const = 0;

   // Returns the shape of the closure joint profile
   // X values are in Girder Path Coordinates.
   // Y = 0 is at the top of the closure joint
   virtual std::shared_ptr<WBFL::Geometry::Shape> GetClosureJointProfile(const CClosureKey& closureKey) const = 0;

   // Returns the height of the segment at the specified location (Xsp is in Segment Path Coordinates)
   virtual Float64 GetSegmentHeight(const CSegmentKey& segmentKey,const CSplicedGirderData* pSplicedGirder,Float64 Xsp) const = 0;

   // Returns true if the segment can be precambered
   virtual bool CanPrecamber(const CSegmentKey& segmentKey) const = 0;

   // Returns the precamber at the center of the segment
   virtual Float64 GetPrecamber(const CSegmentKey& segmentKey) const = 0;

   // Returns the precamber relative to the ends of the girder at the specified location
   virtual Float64 GetPrecamber(const pgsPointOfInterest& poi) const = 0;

   // Returns the precamber relative to the ends of the provided segment at the specified location
   virtual Float64 GetPrecamber(const CPrecastSegmentData* pSegment, Float64 Xs) const = 0;

   // Returns the precamber relative to the support locations during the specified interval at the specified location.
   virtual Float64 GetPrecamber(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const = 0;

   // Returns the slope of the girder due to precamber at the specified location
   virtual Float64 GetPrecamberSlope(const pgsPointOfInterest& poi) const = 0;

   virtual std::vector<WBFL::Geometry::Point2d> GetSegmentBottomFlangeProfile(const CSegmentKey& segmentKey,bool bIncludeClosure) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetSegmentBottomFlangeProfile(const CSegmentKey& segmentKey,const CSplicedGirderData* pSplicedGirder,bool bIncludeClosure) const = 0;
   virtual WBFL::COGO::Direction GetSegmentDirection(const CSegmentKey& segmentKey) const = 0;

   virtual void GetSegmentEndDistance(const CSegmentKey& segmentKey,Float64* pStartEndDistance,Float64* pEndEndDistance) const = 0;
   virtual void GetSegmentEndDistance(const CSegmentKey& segmentKey,const CSplicedGirderData* pSplicedGirder,Float64* pStartEndDistance,Float64* pEndEndDistance) const = 0;
   virtual void GetSegmentBearingOffset(const CSegmentKey& segmentKey,Float64* pStartBearingOffset,Float64* pEndBearingOffset) const = 0;
   virtual void GetSegmentStorageSupportLocations(const CSegmentKey& segmentKey,Float64* pDistFromLeftEnd,Float64* pDistFromRightEnd) const = 0;
   virtual void GetSegmentReleaseSupportLocations(const CSegmentKey& segmentKey,Float64* pDistFromLeftEnd,Float64* pDistFromRightEnd) const = 0;

   virtual const WBFL::Stability::Girder* GetSegmentLiftingStabilityModel(const CSegmentKey& segmentKey) const = 0;
   virtual const WBFL::Stability::LiftingStabilityProblem* GetSegmentLiftingStabilityProblem(const CSegmentKey& segmentKey) const = 0;
   virtual const WBFL::Stability::LiftingStabilityProblem* GetSegmentLiftingStabilityProblem(const CSegmentKey& segmentKey,const HANDLINGCONFIG& handlingConfig,std::shared_ptr<ISegmentLiftingDesignPointsOfInterest> pPoiD) const = 0;

   virtual const WBFL::Stability::Girder* GetSegmentHaulingStabilityModel(const CSegmentKey& segmentKey) const = 0;
   virtual const WBFL::Stability::HaulingStabilityProblem* GetSegmentHaulingStabilityProblem(const CSegmentKey& segmentKey) const = 0;
   virtual const WBFL::Stability::HaulingStabilityProblem* GetSegmentHaulingStabilityProblem(const CSegmentKey& segmentKey,const HANDLINGCONFIG& handlingConfig,std::shared_ptr<ISegmentHaulingDesignPointsOfInterest> pPOId) const = 0;

   // Returns the elevation of web-flange intersections that are included in principal web shear checks
   // The key is the elevation in girder section coordinates and the value is descriptive text
   virtual std::vector<std::tuple<Float64, Float64, std::_tstring>> GetWebSections(const pgsPointOfInterest& poi) const = 0;
};

/*****************************************************************************
INTERFACE
   IGirderTendonGeometry

DESCRIPTION
   Interface for obtaining information about spliced girder ducts and tendons
*****************************************************************************/
// {209DA239-91BD-464c-895F-D1398A48125C}
DEFINE_GUID(IID_IGirderTendonGeometry, 
0x209da239, 0x91bd, 0x464c, 0x89, 0x5f, 0xd1, 0x39, 0x8a, 0x48, 0x12, 0x5c);
class IGirderTendonGeometry
{
public:
   // returns the number of ducts in a girder
   virtual DuctIndexType GetDuctCount(const CGirderKey& girderKey) const = 0;

   // returns the start and end location of the duct in girder coordinates
   virtual void GetDuctRange(const CGirderKey& girderKey, DuctIndexType ductIdx, Float64* pXgs, Float64* pXge) const = 0;

   // returns true if the poi is within the bounds of the duct
   virtual bool IsOnDuct(const pgsPointOfInterest& poi, DuctIndexType ductIdx) const = 0;

   // returns the geometric centerline of a duct as a series of points. 
   // use this to plot ducts in the UI
   virtual std::vector<WBFL::Geometry::Point2d> GetDuctCenterline(const CGirderKey& girderKey,DuctIndexType ductIdx) const = 0;
   virtual std::vector<WBFL::Geometry::Point3d> GetDuctCenterline3d(const CGirderKey& girderKey,DuctIndexType ductIdx) const = 0;

   // returns the geometric centerline of a duct for the duct configuration given. use this to plot ducts in the UI
   // if pGirder is nullptr, the current bridge model is used, otherwise the provided girder is used to get height values
   virtual std::vector<WBFL::Geometry::Point2d> GetDuctCenterline(const CGirderKey& girderKey, const CSplicedGirderData* pGirder, DuctIndexType ductIdx, const CPTData* pPTData) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetDuctCenterline(const CGirderKey& girderKey, const CSplicedGirderData* pGirder, const CDuctData* pDuctData) const = 0;

   // returns the location of the centerline of the duct in girder section coordinates given a location in girder coordinates
   virtual std::optional<WBFL::Geometry::Point2d> GetGirderDuctPoint(const CGirderKey& girderKey,Float64 Xg,DuctIndexType ductIdx) const = 0;

   // returns the location of the centerline of the duct in girder section coordinates given a POI
   virtual std::optional<WBFL::Geometry::Point2d> GetGirderDuctPoint(const pgsPointOfInterest& poi,DuctIndexType ductIdx) const = 0;

   // returns the diameter of the duct
   virtual Float64 GetOutsideDiameter(const CGirderKey& girderKey,DuctIndexType ductIdx) const = 0;
   virtual Float64 GetInsideDiameter(const CGirderKey& girderKey,DuctIndexType ductIdx) const = 0;
   virtual Float64 GetNominalDiameter(const CGirderKey& girderKey, DuctIndexType ductIdx) const = 0;

   virtual Float64 GetInsideDuctArea(const CGirderKey& girderKey,DuctIndexType ductIdx) const = 0;

   // returns number of strands in a duct
   virtual StrandIndexType GetTendonStrandCount(const CGirderKey& girderKey,DuctIndexType ductIdx) const = 0;

   // returns the area of the tendon
   virtual Float64 GetGirderTendonArea(const CGirderKey& girderKey,IntervalIndexType intervalIdx,DuctIndexType ductIdx) const = 0;

   // get the slope of a tendon. Slope is in the form of a 3D vector. Z (along the length of the girder) 
   // is always 1.0. X is the slope in plan, positive to the right. Y is the slope in elevation along
   // the length of the girder. Slope is rise over run so it is computed as X/Z and Y/Z, however, Z is
   // always 1.0 so X and Y give the direct value for slope
   virtual WBFL::Geometry::Vector3d GetGirderTendonSlope(const pgsPointOfInterest& poi,DuctIndexType ductIdx) const = 0;

   // get the slope of a tendon
   virtual WBFL::Geometry::Vector3d GetGirderTendonSlope(const CGirderKey& girderKey,Float64 Xg,DuctIndexType ductIdx) const = 0;

   // returns the minimum radius of curvature of the tendon
   virtual Float64 GetMinimumRadiusOfCurvature(const CGirderKey& girderKey,DuctIndexType ductIdx) const = 0;

   // returns the jacking force
   virtual Float64 GetPjack(const CGirderKey& girderKey,DuctIndexType ductIdx) const = 0;
   virtual Float64 GetFpj(const CGirderKey& girderKey,DuctIndexType ductIdx) const = 0;

   // returns the distance from the top of the non-composite girder to the CG of the tendon
   // adjustments are made for the tendon being shifted within the duct
   virtual Float64 GetGirderDuctOffset(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,DuctIndexType ductIdx) const = 0;

   // returns the centerline length of the duct curve
   virtual Float64 GetDuctLength(const CGirderKey& girderKey,DuctIndexType ductIdx) const = 0;

   // returns the distance from the CG of the girder to the tendon in the specified duct
   // at the specified interval. eccentricity is based on the current section properties mode.
   // adjustments are made for the tendon being shifted within the duct
   virtual WBFL::Geometry::Point2d GetGirderTendonEccentricity(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,DuctIndexType ductIdx) const = 0;

   // returns the distance from the CG of the girder to the tendon in the specified duct
   // at the specified interval. eccentricity is based on the specified section properties type.
   // adjustments are made for the tendon being shifted within the duct
   virtual WBFL::Geometry::Point2d GetGirderTendonEccentricity(pgsTypes::SectionPropertyType spType,IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,DuctIndexType ductIdx) const = 0;

   // returns the cumulative angular change of the tendon path between one end of the tendon and a poi
   virtual Float64 GetGirderTendonAngularChange(const pgsPointOfInterest& poi,DuctIndexType ductIdx,pgsTypes::MemberEndType endType) const = 0;

   // returns the angular change of the tendon path between two POIs
   // if poi1 is to the left of poi2, it is assumed that jacking is from the left end otherwise it is from the right end
   virtual Float64 GetGirderTendonAngularChange(const pgsPointOfInterest& poi1,const pgsPointOfInterest& poi2,DuctIndexType ductIdx) const = 0;

   // returns the end from which the PT tendon is jacked
   virtual pgsTypes::JackingEndType GetJackingEnd(const CGirderKey& girderKey,DuctIndexType ductIdx) const = 0;

   // returns the area of tendon on the top half of the girder. See Figure C5.7.3.4.2-3
   virtual Float64 GetGirderAptTopHalf(const pgsPointOfInterest& poi) const = 0;

   // returns the area of tendon on the bottom half of the girder. See Figure C5.7.3.4.2-3
   virtual Float64 GetGirderAptBottomHalf(const pgsPointOfInterest& poi) const = 0;
};


/*****************************************************************************
INTERFACE
ISegmentTendonGeometry

DESCRIPTION
Interface for obtaining information about precast segment ducts and tendons
*****************************************************************************/
// {F0A93444-F4D5-402E-A8E4-E6A82050B4B7}
DEFINE_GUID(IID_ISegmentTendonGeometry,
   0xf0a93444, 0xf4d5, 0x402e, 0xa8, 0xe4, 0xe6, 0xa8, 0x20, 0x50, 0xb4, 0xb7);

class ISegmentTendonGeometry
{
public:
   // returns the number of ducts in a segment
   virtual DuctIndexType GetDuctCount(const CSegmentKey& segmentKey) const = 0;

   // returns the maximum number of ducts in all of the segments in the girder
   virtual DuctIndexType GetMaxDuctCount(const CGirderKey& girderKey) const = 0;

   // returns true if the poi is within the bounds of the duct
   virtual bool IsOnDuct(const pgsPointOfInterest& poi) const = 0;

   // returns the geometric centerline of a duct as a series of points. 
   // use this to plot ducts in the UI
   virtual std::vector<WBFL::Geometry::Point2d> GetDuctCenterline(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const = 0;
   virtual std::vector<WBFL::Geometry::Point3d> GetDuctCenterline3d(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const = 0;

   // returns the geometric centerline of a duct for the duct configuration given. use this to plot ducts in the UI
   // if pSegment is nullptr, the current bridge model is used, otherwise the provided segment is used to  get height values
   virtual std::vector<WBFL::Geometry::Point2d> GetDuctCenterline(const CSegmentKey& segmentKey, const CPrecastSegmentData* pSegment, DuctIndexType ductIdx, const CSegmentPTData* pPTData) const = 0;
   virtual std::vector<WBFL::Geometry::Point2d> GetDuctCenterline(const CSegmentKey& segmentKey, const CPrecastSegmentData* pSegment, const CSegmentDuctData* pDuctData) const = 0;

   // returns the location of the centerline of the duct in girder section coordinates given a location in segment coordinates
   virtual std::optional<WBFL::Geometry::Point2d> GetSegmentDuctPoint(const CSegmentKey& segmentKey, Float64 Xs, DuctIndexType ductIdx) const = 0;

   // returns the location of the centerline of the duct in girder section coordinates given a POI
   virtual std::optional<WBFL::Geometry::Point2d> GetSegmentDuctPoint(const pgsPointOfInterest& poi, DuctIndexType ductIdx) const = 0;

   // returns the location of the center of the specified duct for the duct configuration given. use this to plot ducts in the UI for girder cross sections
   // if pSegment is nullptr, the current bridge model is used, otherwise the provided pSegment is used
   virtual WBFL::Geometry::Point3d GetSegmentDuctPoint3d(const pgsPointOfInterest& poi, const CPrecastSegmentData* pSegment, DuctIndexType ductIdx) const = 0;
   virtual WBFL::Geometry::Point3d GetSegmentDuctPoint3d(const pgsPointOfInterest& poi, const CPrecastSegmentData* pSegment, const CSegmentDuctData* pDuctData) const = 0;

   // returns the diameter of the duct
   virtual Float64 GetOutsideDiameter(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const = 0;
   virtual Float64 GetInsideDiameter(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const = 0;
   virtual Float64 GetNominalDiameter(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const = 0;

   virtual Float64 GetInsideDuctArea(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const = 0;

   // returns number of strands in a duct
   virtual StrandIndexType GetTendonStrandCount(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const = 0;

   // returns the area of the tendon
   virtual Float64 GetSegmentTendonArea(const CSegmentKey& segmentKey, IntervalIndexType intervalIdx, DuctIndexType ductIdx) const = 0;

   // get the slope of a tendon. Slope is in the form of a 3D vector. Z (along the length of the girder) 
   // is always 1.0. X is the slope in plan, positive to the right. Y is the slope in elevation along
   // the length of the girder. Slope is rise over run so it is computed as X/Z and Y/Z, however, Z is
   // always 1.0 so X and Y give the direct value for slope
   virtual WBFL::Geometry::Vector3d GetSegmentTendonSlope(const pgsPointOfInterest& poi, DuctIndexType ductIdx) const = 0;

   // get the slope of a tendon
   virtual WBFL::Geometry::Vector3d GetSegmentTendonSlope(const CSegmentKey& segmentKey, Float64 Xs, DuctIndexType ductIdx) const = 0;

   // returns the minimum radius of curvature of the tendon
   virtual Float64 GetMinimumRadiusOfCurvature(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const = 0;

   // returns the jacking force
   virtual Float64 GetPjack(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const = 0;
   virtual Float64 GetFpj(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const = 0;

   // returns the distance from the top of the non-composite girder to the CG of the tendon
   // adjustments are made for the tendon being shifted within the duct
   virtual Float64 GetSegmentDuctOffset(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, DuctIndexType ductIdx) const = 0;

   // returns the centerline length of the duct curve
   virtual Float64 GetDuctLength(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const = 0;

   // returns the distance from the CG of the girder to the tendon in the specified duct
   // at the specified interval. eccentricity is based on the current section properties mode.
   // adjustments are made for the tendon being shifted within the duct
   virtual WBFL::Geometry::Point2d GetSegmentTendonEccentricity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, DuctIndexType ductIdx) const = 0;

   // returns the distance from the CG of the girder to the tendon in the specified duct
   // at the specified interval. eccentricity is based on the specified section properties type.
   // adjustments are made for the tendon being shifted within the duct
   virtual WBFL::Geometry::Point2d GetSegmentTendonEccentricity(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, DuctIndexType ductIdx) const = 0;

   // returns the cumulative angular change of the tendon path between one end of the tendon and a poi
   virtual Float64 GetSegmentTendonAngularChange(const pgsPointOfInterest& poi, DuctIndexType ductIdx, pgsTypes::MemberEndType endType) const = 0;

   // returns the angular change of the tendon path between two POIs
   // if poi1 is to the left of poi2, it is assumed that jacking is from the left end otherwise it is from the right end
   virtual Float64 GetSegmentTendonAngularChange(const pgsPointOfInterest& poi1, const pgsPointOfInterest& poi2, DuctIndexType ductIdx) const = 0;

   // returns the end from which the PT tendon is jacked
   virtual pgsTypes::JackingEndType GetJackingEnd(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const = 0;

   // returns the area of tendon on the top half of the girder. See Figure C5.7.3.4.2-3
   virtual Float64 GetSegmentAptTopHalf(const pgsPointOfInterest& poi) const = 0;

   // returns the area of tendon on the bottom half of the girder. See Figure C5.7.3.4.2-3
   virtual Float64 GetSegmentAptBottomHalf(const pgsPointOfInterest& poi) const = 0;
};
