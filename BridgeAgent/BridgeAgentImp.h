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

#include <CoordGeom/XCoordGeom.h>
#include <IFace\Project.h> // For EventSink
#include <IFace\Alignment.h>
#include <IFace\Intervals.h>
#include <IFace\ExtendUI.h>

#include <PgsExt\PoiMgr.h>
#include <PgsExt\PoiKey.h>
#include <PgsExt\InputStatus.h>

#include <PsgLib\DeckRebarData.h>
#include <PsgLib\RailingSystem.h>
#include <PsgLib\ConcreteMaterial.h>
#include <PsgLib\PTData.h>

#include "BridgeGeometryModelBuilder.h"
#include "BridgeModelBuilder.h"
#include "FlangeWidthCalculator.h"
#include "GirderSectionCalculator.h"
#include <GenericBridgeModel/BridgePlanGeometry.h>
#include <GenericBridgeModel/DeckShapeModel.h>
#include "BridgeStrands.h"
#include "DeckQuantityCalculator.h"
#include "SegmentQuantities.h"
#include "HarpedStrandOffsetCalculator.h"
#include "PermanentStrandSequence.h"
#include "StrandFillPattern.h"
#include "StrandModelBuilder.h"

#include <memory>

#include <Math\PolynomialFunction.h>
#include <Math\CompositeFunction.h>
#include <Math\LinearFunction.h>

#include "ConcreteManager.h"
#include "IntervalManager.h"


class gmTrafficBarrier;
class ConfigStrandFillTool;
class CStrandData;

namespace WBFL
{
   namespace Materials
   {
      class PsStrand;
   };
};

/////////////////////////////////////////////////////////////////////////////
// CBridgeAgentImp
class CBridgeAgentImp : public WBFL::EAF::Agent,
   public IRoadway,
   public IGeometry,
   public IBridge,
   public IMaterials,
   public IStrandGeometry,
   public ILongRebarGeometry,
   public IStirrupGeometry,
   public IPointOfInterest,
   public ISectionProperties,
   public IShapes,
   public IBarriers,
   public ISegmentLiftingPointsOfInterest,
   public ISegmentHaulingPointsOfInterest,
   public IBridgeDescriptionEventSink,
   public ISpecificationEventSink,
   public ILossParametersEventSink,
   public IUserDefinedLoads,
   public ITempSupport,
   public IGirder,
   public IGirderTendonGeometry,
   public ISegmentTendonGeometry,
   public IIntervals
{
public:
   CBridgeAgentImp() : WBFL::EAF::Agent(),
      m_LOTFSectionPropertiesKey(CSegmentKey(INVALID_INDEX,INVALID_INDEX,INVALID_INDEX),0.0,INVALID_INDEX)
	{
      m_Level        = 0;

      m_bUserLoadsValidated  = false;
      m_bDeckParametersValidated = false;

      m_DeltaX = 0;
      m_DeltaY = 0;
	}

   // callback IDs for the status callbacks we register

// IAgent
public:
   std::_tstring GetName() const override { return _T("BridgeAgent"); }
   bool RegisterInterfaces() override;
	bool Init() override;
	bool Reset() override;
	bool ShutDown() override;
   CLSID GetCLSID() const override;

// IRoadway
public:
   WBFL::Geometry::Point2d GetStartPoint(Float64 n,Float64* pStartStation,Float64* pStartElevation,Float64* pGrade) const override;
   WBFL::Geometry::Point2d GetEndPoint(Float64 n,Float64* pEndStation,Float64* pEndlevation,Float64* pGrade) const override;
   Float64 GetSlope(Float64 station,Float64 offset) const override;
   Float64 GetProfileGrade(Float64 station) const override;
   Float64 GetElevation(Float64 station,Float64 offset) const override;
   WBFL::COGO::Direction GetBearing(Float64 station) const override;
   WBFL::COGO::Direction GetBearingNormal(Float64 station) const override;
   WBFL::Geometry::Point2d GetPoint(Float64 station,Float64 offset,const std::optional<WBFL::COGO::Direction>& pBearing,pgsTypes::PlanCoordinateType pcType) const override;
   void GetStationAndOffset(pgsTypes::PlanCoordinateType pcType,const WBFL::Geometry::Point2d& point,Float64* pStation,Float64* pOffset) const override;
   IndexType GetCurveCount() const override;
   std::shared_ptr<const WBFL::COGO::CompoundCurve> GetCurve(IndexType idx, pgsTypes::PlanCoordinateType pcType) const override;
   HCURVESTATIONS GetCurveStations(IndexType hcIdx) const override;
   IndexType GetVertCurveCount() const override;
   std::shared_ptr<const WBFL::COGO::VerticalCurve> GetVertCurve(IndexType idx) const override;
   std::vector<WBFL::Geometry::Point2d> GetRoadwaySurface(Float64 station,const WBFL::COGO::Angle& pSkewAngle) const override;
   IndexType GetCrownPointIndexCount(Float64 station) const override;
   IndexType GetAlignmentPointIndex(Float64 station) const override;
   Float64 GetAlignmentOffset(IndexType crownPointIdx, Float64 station) const override;
   IndexType GetProfileGradeLineIndex(Float64 station) const override;
   Float64 GetProfileGradeLineOffset(IndexType crownPointIdx, Float64 station) const override;

// IGeometry
public:
   WBFL::COGO::Angle Angle(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& vertex,const WBFL::Geometry::Point2d& to) const override;
   Float64 Area(const std::vector<WBFL::Geometry::Point2d>& points) const override;
   Float64 Distance(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to) const override;
   WBFL::COGO::Direction Direction(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to) const override;
   std::pair<Float64,WBFL::COGO::Direction> Inverse(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to) const override;
   WBFL::Geometry::Point2d ByDistAngle(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to,Float64 dist,const WBFL::COGO::Angle& angle,Float64 offset) const override;
   WBFL::Geometry::Point2d ByDistDefAngle(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to,Float64 dist,const WBFL::COGO::Angle& defAngle,Float64 offset) const override;
   WBFL::Geometry::Point2d ByDistDir(const WBFL::Geometry::Point2d& from,Float64 dist,const WBFL::COGO::Direction& direction,Float64 offset) const override;
   WBFL::Geometry::Point2d PointOnLine(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to,Float64 dist,Float64 offset) const override;
   std::pair<WBFL::Geometry::Point2d,WBFL::Geometry::Point2d> ParallelLineByPoints(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to,Float64 offset) const override;
   WBFL::Geometry::LineSegment2d ParallelLineSegment(const WBFL::Geometry::LineSegment2d& segment,Float64 offset) const override;
   WBFL::Geometry::Point2d Bearings(const WBFL::Geometry::Point2d& p1,const WBFL::COGO::Direction& dir1,Float64 offset1,const WBFL::Geometry::Point2d& p2,const WBFL::COGO::Direction& dir2,Float64 offset2) const override;
   WBFL::Geometry::Point2d BearingCircle(const WBFL::Geometry::Point2d& p1,const WBFL::COGO::Direction& direction,Float64 offset,const WBFL::Geometry::Point2d& center,Float64 radius,const WBFL::Geometry::Point2d& nearest) const override;
   WBFL::Geometry::Point2d Circles(const WBFL::Geometry::Point2d& p1,Float64 r1,const WBFL::Geometry::Point2d& p2,Float64 r2,const WBFL::Geometry::Point2d& nearest) const override;
   WBFL::Geometry::Point2d LineByPointsCircle(const WBFL::Geometry::Point2d& p1,const WBFL::Geometry::Point2d& p2,Float64 offset,const WBFL::Geometry::Point2d& center,Float64 radius,const WBFL::Geometry::Point2d& nearest) const override;
   WBFL::Geometry::Point2d LinesByPoints(const WBFL::Geometry::Point2d& p11,const WBFL::Geometry::Point2d& p12,Float64 offset1,const WBFL::Geometry::Point2d& p21,const WBFL::Geometry::Point2d& p22,Float64 offset2) const override;
   WBFL::Geometry::Point2d Lines(const WBFL::Geometry::LineSegment2d& l1,Float64 offset1,const WBFL::Geometry::LineSegment2d& l2,Float64 offset2) const override;
   WBFL::Geometry::Point2d LineSegmentCircle(const WBFL::Geometry::LineSegment2d& segment,Float64 offset,const WBFL::Geometry::Point2d& center,Float64 radius,const WBFL::Geometry::Point2d& nearest) const override;
   WBFL::Geometry::Point2d PointOnLineByPoints(const WBFL::Geometry::Point2d& point,const WBFL::Geometry::Point2d& start,const WBFL::Geometry::Point2d& end,Float64 offset) const override;
   WBFL::Geometry::Point2d PointOnLineSegment(const WBFL::Geometry::Point2d& point,const WBFL::Geometry::LineSegment2d& segment,Float64 offset) const override;
   std::vector<WBFL::Geometry::Point2d> Arc(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& vertex,const WBFL::Geometry::Point2d& to,IndexType nParts) const override;
   std::vector<WBFL::Geometry::Point2d> BetweenPoints(const WBFL::Geometry::Point2d& from,const WBFL::Geometry::Point2d& to,IndexType nParts) const override;
   std::vector<WBFL::Geometry::Point2d> LineSegment(const WBFL::Geometry::LineSegment2d& segment,IndexType nParts) const override;
   std::vector<WBFL::Geometry::Point2d> CompoundCurve(const WBFL::COGO::CompoundCurve& curve,IndexType nParts) const override;
   std::vector<WBFL::Geometry::Point2d> Path(const WBFL::COGO::Path& path,IndexType nParts,Float64 start,Float64 end) const override;
   std::pair<WBFL::Geometry::Point2d,WBFL::Geometry::Point2d> External(const WBFL::Geometry::Point2d& center1,Float64 radius1,const WBFL::Geometry::Point2d& center2,Float64 radius2,WBFL::COGO::TangentSign sign) const override;
   std::pair<WBFL::Geometry::Point2d,WBFL::Geometry::Point2d> Cross(const WBFL::Geometry::Point2d& center1,Float64 radius1,const WBFL::Geometry::Point2d& center2,Float64 radius2,WBFL::COGO::TangentSign sign) const override;
   WBFL::Geometry::Point2d Point(const WBFL::Geometry::Point2d& center,Float64 radius,const WBFL::Geometry::Point2d& point,WBFL::COGO::TangentSign sign) const override;

// IBridge
public:
   bool IsAsymmetricGirder(const CGirderKey& girderKey) const override;
   bool HasAsymmetricGirders() const override;
   bool HasAsymmetricPrestressing() const override;
   bool HasTiltedGirders() const override;
   Float64 GetLength() const override;
   Float64 GetSpanLength(SpanIndexType span) const override;
   Float64 GetGirderLayoutLength(const CGirderKey& girderKey) const override;
   Float64 GetGirderSpanLength(const CGirderKey& girderKey) const override;
   Float64 GetGirderLength(const CGirderKey& girderKey) const override;
   Float64 GetAlignmentOffset() const override;
   SpanIndexType GetSpanCount() const override;
   PierIndexType GetPierCount() const override;
   SupportIndexType GetTemporarySupportCount() const override;
   GroupIndexType GetGirderGroupCount() const override;
   GirderIndexType GetGirderCount(GroupIndexType grpIdx) const override;
   GirderIndexType GetGirderlineCount() const override;
   CGirderKey GetGirderInLine(GirderIndexType gdrLineIdx, GroupIndexType grpIdx) const override;
   CSpanKey GetSpanInLine(GirderIndexType gdrLineIdx, SpanIndexType spanIdx) const override;
   void GetGirderline(GirderIndexType gdrLineIdx, std::vector<CGirderKey>* pvGirderKeys) const override;
   void GetGirderline(GirderIndexType gdrLineIdx, GroupIndexType startGroupIdx, GroupIndexType endGroupIdx, std::vector<CGirderKey>* pvGirderKeys) const override;
   void GetGirderline(const CGirderKey& girderKey, std::vector<CGirderKey>* pvGirderKeys) const override;
   GirderIndexType GetGirderCountBySpan(SpanIndexType spanIdx) const override;
   SegmentIndexType GetSegmentCount(const CGirderKey& girderKey) const override;
   SegmentIndexType GetSegmentCount(GroupIndexType grpIdx,GirderIndexType gdrIdx) const override;
   PierIndexType GetGirderGroupStartPier(GroupIndexType grpIdx) const override;
   PierIndexType GetGirderGroupEndPier(GroupIndexType grpIdx) const override;
   void GetGirderGroupPiers(GroupIndexType grpIdx,PierIndexType* pStartPierIdx,PierIndexType* pEndPierIdx) const override;
   SpanIndexType GetGirderGroupStartSpan(GroupIndexType grpIdx) const override;
   SpanIndexType GetGirderGroupEndSpan(GroupIndexType grpIdx) const override;
   void GetGirderGroupSpans(GroupIndexType grpIdx,SpanIndexType* pStartSpanIdx,SpanIndexType* pEndSpanIdx) const override;
   GroupIndexType GetGirderGroupIndex(SpanIndexType spanIdx) const override;
   void GetGirderGroupIndex(PierIndexType pierIdx,GroupIndexType* pBackGroupIdx,GroupIndexType* pAheadGroupIdx) const override;
   void GetDistanceBetweenGirders(const pgsPointOfInterest& poi,Float64 *pLeft,Float64* pRight) const override;
   void GetBottomFlangeClearance(const pgsPointOfInterest& poi,Float64* pLeft,Float64* pRight) const override;
   std::vector<Float64> GetGirderSpacing(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace,pgsTypes::MeasurementLocation measureLocation,pgsTypes::MeasurementType measureType) const override;
   std::vector<Float64> GetGirderSpacingAtTemporarySupport(SupportIndexType tsIdx, pgsTypes::PierFaceType pierFace, pgsTypes::MeasurementLocation measureLocation, pgsTypes::MeasurementType measureType) const override;
   Float64 GetGirderOffset(GirderIndexType gdrIdx,PierIndexType pierIdx,pgsTypes::PierFaceType pierFace,pgsTypes::OffsetMeasurementType offsetMeasureDatum) const override;
   std::vector<SpaceBetweenGirder> GetGirderSpacing(Float64 station) const override;
   std::vector<Float64> GetGirderSpacing(SpanIndexType spanIdx,Float64 Xspan) const override;
   void GetSpacingAlongGirder(const CGirderKey& girderKey,Float64 Xg,Float64* leftSpacing,Float64* rightSpacing) const override;
   void GetSpacingAlongGirder(const pgsPointOfInterest& poi,Float64* leftSpacing,Float64* rightSpacing) const override;
   std::vector<SpaceBetweenGirder> GetGirderSpacingAtBottomClGirder(Float64 station) const override;
   std::vector<std::pair<SegmentIndexType,Float64>> GetSegmentLengths(const CSpanKey& spanKey) const override;
   Float64 GetSegmentLength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentSpanLength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentLayoutLength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentFramingLength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentPlanLength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentSlope(const CSegmentKey& segmentKey) const override;
   Float64 GetSlabOffset(const CSegmentKey& segmentKey, pgsTypes::MemberEndType end) const override;
   void GetSlabOffset(const CSegmentKey& segmentKey, Float64* pStart, Float64* pEnd) const override;
   Float64 GetElevationAdjustment(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetRotationAdjustment(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetSpanLength(SpanIndexType spanIdx, GirderIndexType gdrIdx) const override;
   Float64 GetSpanLength(const CSpanKey& spanKey) const override;
   Float64 GetFullSpanLength(const CSpanKey& spanKey) const override;
   Float64 GetGirderlineLength(GirderIndexType gdrLineIdx) const override;
   Float64 GetCantileverLength(SpanIndexType spanIdx,GirderIndexType gdrIdx,pgsTypes::MemberEndType endType) const override;
   Float64 GetCantileverLength(const CSpanKey& spanKey,pgsTypes::MemberEndType endType) const override;
   Float64 GetSegmentStartEndDistance(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentEndEndDistance(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentStartBearingOffset(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentEndBearingOffset(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentStartSupportLength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentEndSupportLength(const CSegmentKey& segmentKey) const override;
   Float64 GetCLPierToCLBearingDistance(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,pgsTypes::MeasurementType measure) const override;
   Float64 GetCLPierToSegmentEndDistance(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,pgsTypes::MeasurementType measure) const override;
   Float64 GetSegmentOffset(const CSegmentKey& segmentKey,Float64 station) const override;
   WBFL::COGO::Angle GetSegmentAngle(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType) const override;
   WBFL::COGO::Angle GetSegmentSkewAngle(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType) const override;
   WBFL::COGO::Direction GetSegmentBearing(const CSegmentKey& segmentKey) const override;
   WBFL::COGO::Direction GetSegmentNormal(const CSegmentKey& segmentKey) const override;
   CSegmentKey GetSegmentAtPier(PierIndexType pierIdx,const CGirderKey& girderKey) const override;
   void GetSegmentsAtPier(PierIndexType pierIdx, GirderIndexType gdrIdx, CSegmentKey* pBackSegmentKey, CSegmentKey* pAheadSegmentKey) const override;
   void GetSpansForSegment(const CSegmentKey& segmentKey,SpanIndexType* pStartSpanIdx,SpanIndexType* pEndSpanIdx) const override;
   void ResolveSegmentVariation(const CPrecastSegmentData* pSegment, std::array<Float64, 4>& Xhp) const override;
   GDRCONFIG GetSegmentConfiguration(const CSegmentKey& segmentKey) const override;
   void ModelCantilevers(const CSegmentKey& segmentKey,bool* pbLeftCantilever,bool* pbRightCantilever) const override;
   void ModelCantilevers(const CSegmentKey& segmentKey, Float64 leftSupportDistance, Float64 rightSupportDistance, bool* pbLeftCantilever, bool* pbRightCantilever) const override;
   std::optional<SpanIndexType> GetSpan(Float64 station) const override;
   WBFL::Geometry::Point2d GetPoint(const CSegmentKey& segmentKey,Float64 Xpoi,pgsTypes::PlanCoordinateType pcType) const override;
   WBFL::Geometry::Point2d GetPoint(const pgsPointOfInterest& poi,pgsTypes::PlanCoordinateType pcType) const override;
   std::optional<WBFL::Geometry::Point2d> GetSegmentPierIntersection(const CSegmentKey& segmentKey,PierIndexType pierIdx,pgsTypes::PlanCoordinateType pcType) const override;
   std::optional<WBFL::Geometry::Point2d> GetSegmentTempSupportIntersection(const CSegmentKey& segmentKey,SupportIndexType tsIdx,pgsTypes::PlanCoordinateType pcType) const override;
   void GetStationAndOffset(const CSegmentKey& segmentKey,Float64 Xpoi,Float64* pStation,Float64* pOffset) const override;
   void GetStationAndOffset(const pgsPointOfInterest& poi,Float64* pStation,Float64* pOffset) const override;
   bool IsInteriorGirder(const CGirderKey& girderKey) const override;
   bool IsExteriorGirder(const CGirderKey& girderKey) const override;
   bool IsLeftExteriorGirder(const CGirderKey& girderKey) const override;
   bool IsRightExteriorGirder(const CGirderKey& girderKey) const override;
   bool IsObtuseCorner(const CSpanKey& spanKey,pgsTypes::MemberEndType endType) const override;
   bool AreGirderTopFlangesRoughened(const CSegmentKey& segmentKey) const override;
   Float64 GetClosureJointLength(const CClosureKey& closureKey) const override;
   void GetClosureJointSize(const CClosureKey& closureKey,Float64* pLeft,Float64* pRight) const override;
   WBFL::COGO::Angle GetAngleBetweenSegments(const CClosureKey& closureKey) const override;
   void GetPierDiaphragmSize(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace,Float64* pW,Float64* pH) const override;
   void GetPierDiaphragmSize(const CPierData2& pierData,pgsTypes::PierFaceType pierFace,Float64* pW,Float64* pH) const override;
   bool DoesPierDiaphragmLoadGirder(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace) const override;
   Float64 GetPierDiaphragmLoadLocation(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endTYpe) const override;
   std::vector<IntermediateDiaphragm> GetPrecastDiaphragms(const CSegmentKey& segmentKey) const override;
   std::vector<IntermediateDiaphragm> GetCastInPlaceDiaphragms(const CSpanKey& spanKey) const override;
   pgsTypes::SupportedDeckType GetDeckType() const override;
   pgsTypes::WearingSurfaceType GetWearingSurfaceType() const override;
   bool IsCompositeDeck() const override;
   bool HasOverlay() const override;
   bool IsFutureOverlay() const override;
   Float64 GetOverlayWeight() const override;
   Float64 GetOverlayDepth(IntervalIndexType interval) const override;
   Float64 GetSacrificalDepth() const override;
   Float64 GetFillet() const override;
   Float64 GetAssumedExcessCamber(SpanIndexType spanIdx,GirderIndexType gdr) const override;
   Float64 GetGrossSlabDepth(const pgsPointOfInterest& poi) const override;
   Float64 GetStructuralSlabDepth(const pgsPointOfInterest& poi) const override;
   Float64 GetCastSlabDepth(const pgsPointOfInterest& poi) const override;
   Float64 GetPanelDepth(const pgsPointOfInterest& poi) const override;
   pgsTypes::HaunchInputDepthType GetHaunchInputDepthType() const override;
   Float64 GetLeftSlabEdgeOffset(Float64 Xb) const override;
   Float64 GetRightSlabEdgeOffset(Float64 Xb) const override;
   Float64 GetLeftSlabOverhang(Float64 Xb) const override;
   Float64 GetRightSlabOverhang(Float64 Xb) const override;
   Float64 GetLeftSlabOverhang(SpanIndexType spanIdx,Float64 Xspan) const override;
   Float64 GetRightSlabOverhang(SpanIndexType spanIdx,Float64 Xspan) const override;
   DeckOverhangDetails GetDeckOverhangDetails(const pgsPointOfInterest& poi,pgsTypes::SideType side,pgsTypes::DeckOverhangMeasurementType measure) const override;
   bool HasDeckOverhang() const override;
   Float64 GetLeftSlabEdgeOffset(PierIndexType pierIdx) const override;
   Float64 GetRightSlabEdgeOffset(PierIndexType pierIdx) const override;
   Float64 GetLeftCurbOffset(Float64 Xb) const override;
   Float64 GetRightCurbOffset(Float64 Xb) const override;
   Float64 GetLeftCurbOffset(SpanIndexType spanIdx,Float64 Xspan) const override;
   Float64 GetRightCurbOffset(SpanIndexType spanIdx,Float64 Xspan) const override;
   Float64 GetLeftCurbOffset(PierIndexType pierIdx) const override;
   Float64 GetRightCurbOffset(PierIndexType pierIdx) const override;
   Float64 GetCurbToCurbWidth(const pgsPointOfInterest& poi) const override;
   Float64 GetCurbToCurbWidth(const CSegmentKey& segmentKey,Float64 Xs) const override;
   Float64 GetCurbToCurbWidth(Float64 Xb) const override;
   Float64 GetLeftInteriorCurbOffset(Float64 Xb) const override;
   Float64 GetRightInteriorCurbOffset(Float64 Xb) const override;
   Float64 GetLeftInteriorCurbOffset(PierIndexType pierIdx) const override;
   Float64 GetRightInteriorCurbOffset(PierIndexType pierIdx) const override;
   Float64 GetInteriorCurbToCurbWidth(Float64 Xb) const override;
   Float64 GetLeftOverlayToeOffset(Float64 Xb) const override;
   Float64 GetRightOverlayToeOffset(Float64 Xb) const override;
   Float64 GetLeftOverlayToeOffset(const pgsPointOfInterest& poi) const override;
   Float64 GetRightOverlayToeOffset(const pgsPointOfInterest& poi) const override;
   std::vector<WBFL::Geometry::Point2d> GetSlabPerimeter(IndexType nPoints,pgsTypes::PlanCoordinateType pcType) const override;
   std::vector<WBFL::Geometry::Point2d> GetSlabPerimeter(SpanIndexType startSpanIdx,SpanIndexType endSpanIdx,IndexType nPoints,pgsTypes::PlanCoordinateType pcType) const override;
   std::vector<WBFL::Geometry::Point2d> GetSlabPerimeter(PierIndexType startPierIdx, Float64 Xstart, PierIndexType endPierIdx, Float64 Xend, IndexType nPoints, pgsTypes::PlanCoordinateType pcType) const override;
   std::vector<WBFL::Geometry::Point2d> GetSpanPerimeter(SpanIndexType spanIdx,IndexType nPoints,pgsTypes::PlanCoordinateType pcType) const override;
   WBFL::Geometry::Point2d GetLeftSlabEdgePoint(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const override;
   WBFL::Geometry::Point3d GetLeftSlabEdgePoint3d(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const override;
   WBFL::Geometry::Point2d GetRightSlabEdgePoint(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const override;
   WBFL::Geometry::Point3d GetRightSlabEdgePoint3d(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const override;
   WBFL::Geometry::Point2d GetLeftCurbLinePoint(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const override;
   WBFL::Geometry::Point3d GetLeftCurbLinePoint3d(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const override;
   WBFL::Geometry::Point2d GetRightCurbLinePoint(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const override;
   WBFL::Geometry::Point3d GetRightCurbLinePoint3d(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,pgsTypes::PlanCoordinateType pcType) const override;
   Float64 GetRoadwayToTopGirderChordDistance(const pgsPointOfInterest& poi) const override;
   Float64 GetTopSlabToTopGirderChordDistance(const pgsPointOfInterest& poi) const override;
   Float64 GetTopSlabToTopGirderChordDistance(const pgsPointOfInterest& poi, Float64 Astart, Float64 Aend) const override;
   IndexType GetDeckCastingRegionCount() const override;
   void GetDeckCastingRegionLimits(IndexType regionIdx, PierIndexType* pStartPierIdx, Float64* pXstart, PierIndexType* pEndPierIdx, Float64* pXend, CCastingRegion::RegionType* pRegionType, IndexType* pSequenceIdx, const CCastDeckActivity* pActivity = nullptr) const override;
   std::vector<WBFL::Geometry::Point2d> GetDeckCastingRegionPerimeter(IndexType regionIdx, IndexType nPoints, pgsTypes::PlanCoordinateType pcType, CCastingRegion::RegionType* pRegionType, IndexType* pSequenceIdx, const CCastDeckActivity* pActivity) const override;
   std::vector<WBFL::Geometry::Point2d> GetDeckCastingRegionPerimeter(IndexType regionIdx, SpanIndexType startSpanIdx, SpanIndexType endSpanIdx, IndexType nPoints, pgsTypes::PlanCoordinateType pcType, CCastingRegion::RegionType* pRegionType, IndexType* pSequenceIdx, const CCastDeckActivity* pActivity) const override;
   Float64 GetPierStation(PierIndexType pierIdx) const override;
   Float64 GetBearingStation(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace) const override;
   void GetWorkingPointLocation(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace,const CGirderKey& girderKey,Float64* pStation,Float64* pOffset) const override;
   WBFL::COGO::Direction GetPierDirection(PierIndexType pierIdx) const override;
   WBFL::COGO::Angle GetPierSkew(PierIndexType pierIdx) const override;
   PierPoints GetPierPoints(PierIndexType pierIdx,pgsTypes::PlanCoordinateType pcType) const override;
   void IsContinuousAtPier(PierIndexType pierIdx,bool* pbLeft,bool* pbRight) const override;
   void IsIntegralAtPier(PierIndexType pierIdx,bool* pbLeft,bool* pbRight) const override;
   std::optional<Float64> GetPierLocationInSegment(PierIndexType pierIdx,const CSegmentKey& segmentKey) const override;
   Float64 GetPierLocationInGirder(PierIndexType pierIdx,const CGirderKey& girderKey) const override;
   std::optional<Float64> GetSkewAngle(Float64 station,LPCTSTR strOrientation) const override;
   pgsTypes::PierModelType GetPierModelType(PierIndexType pierIdx) const override;
   ColumnIndexType GetColumnCount(PierIndexType pierIdx) const override;
   void GetColumnProperties(PierIndexType pierIdx,ColumnIndexType colIdx,bool bSkewAdjust,Float64* pHeight,Float64* pA,Float64* pI) const override;
   Float64 GetColumnLocation(PierIndexType pierIdx, IndexType colIdx) const override;
   Float64 GetColumnLocation(const CPierData2& pierData, IndexType colIdx) const override;
   Float64 GetTopColumnElevation(PierIndexType pierIdx, IndexType colIdx) const override;
   Float64 GetTopColumnElevation(const CPierData2& pierData, IndexType colIdx) const override;
   Float64 GetBottomColumnElevation(const CPierData2& pierData, IndexType colIdx) const override;
   Float64 GetDelta(const CPierData2& pierData) const override;
   Float64 ConvertCrossBeamToPierCoordinate(PierIndexType pierIdx, Float64 Xxb) const override;
   Float64 ConvertCrossBeamToPierCoordinate(const CPierData2& pierData, Float64 Xxb) const override;
   Float64 ConvertCurbLineToCrossBeamCoordinate(const CPierData2& pierData, Float64 Xcl) const override;
   Float64 ConvertPierToCrossBeamCoordinate(const CPierData2& pierData, Float64 Xpier) const override;
   Float64 ConvertCrossBeamToCurbLineCoordinate(const CPierData2& pierData, Float64 Xxb) const override;
   bool ProcessNegativeMoments(SpanIndexType spanIdx) const override;
   pgsTypes::BoundaryConditionType GetBoundaryConditionType(PierIndexType pierIdx) const override;
   pgsTypes::PierSegmentConnectionType GetPierSegmentConnectionType(PierIndexType pierIdx) const override;
   bool IsAbutment(PierIndexType pierIdx) const override;
   bool IsPier(PierIndexType pierIdx) const override;
   bool IsInteriorPier(PierIndexType pierIdx) const override;
   bool IsBoundaryPier(PierIndexType pierIdx) const override;
   std::optional<std::pair<SpanIndexType,Float64>> GetTemporarySupportLocationInSpan(SupportIndexType tsIdx,const CGirderKey& girderKey) const override;
   std::optional<Float64> GetTemporarySupportLocationInSegment(SupportIndexType tsIdx,const CSegmentKey& segmentKey) const override;
   std::optional<Float64> GetTemporarySupportLocationInGirder(SupportIndexType tsIdx,const CGirderKey& girderKey) const override;
   pgsTypes::TemporarySupportType GetTemporarySupportType(SupportIndexType tsIdx) const override;
   Float64 GetTemporarySupportStation(SupportIndexType tsIdx) const override;
   pgsTypes::TempSupportSegmentConnectionType GetSegmentConnectionTypeAtTemporarySupport(SupportIndexType tsIdx) const override;
   void GetSegmentsAtTemporarySupport(GirderIndexType gdrIdx,SupportIndexType tsIdx,CSegmentKey* pLeftSegmentKey,CSegmentKey* pRightSegmentKey) const override;
   WBFL::COGO::Direction GetTemporarySupportDirection(SupportIndexType tsIdx) const override;
   bool HasTemporarySupportElevationAdjustments() const override;
   std::vector<BearingElevationDetails> GetBearingElevationDetails(PierIndexType pierIdx,pgsTypes::PierFaceType face,GirderIndexType gdrIdx, bool bIgnoreUnrecoverableDeformations) const override;
   std::vector<BearingElevationDetails> GetBearingElevationDetailsAtGirderEdges(PierIndexType pierIdx,pgsTypes::PierFaceType face,GirderIndexType gdrIdx) const override;
   void GetPierDisplaySettings(pgsTypes::DisplayEndSupportType* pStartPierType, pgsTypes::DisplayEndSupportType* pEndPierType, PierIndexType* pStartPierNumber) const override;
   Float64 GetDeckThickness() const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetUpperXBeamProfile(PierIndexType pierIdx) const override;
   std::vector<WBFL::Geometry::Point2d> GetUpperXBeamProfile(const CPierData2& pierData) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetLowerXBeamProfile(PierIndexType pierIdx) const override;
   std::vector<WBFL::Geometry::Point2d> GetLowerXBeamProfile(const CPierData2& pierData) const override;
   std::vector<WBFL::Geometry::Point2d> GetBottomXBeamProfile(const CPierData2& pierData) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetXBeamProfile(const CPierData2& pierData, pgsTypes::Stage stage) const override;
   StageIndexType GetStageIndex(pgsTypes::Stage stage) const;
   std::vector<WBFL::Geometry::Point2d> GetPierBottomSurface(const CPierData2& pierData) const override;
   Float64 ConvertPierToCurbLineCoordinate(PierIndexType pierIdx, Float64 Xpier) const override;
   Float64 ConvertPierToCurbLineCoordinate(const CPierData2& pierData, Float64 Xpier) const override;
   Float64 GetElevation(PierIndexType pierIdx, Float64 Xcl) const override;
   Float64 GetElevation(const CPierData2& pierData, Float64 Xcl) const override;
   void CreateDeckProfileFunction(const CPierData2& pierData, WBFL::Math::PiecewiseFunction* pFN) const override;
   Float64 GetMaxColumnHeight(PierIndexType pierIdx) const override;
   Float64 ConvertPierToCrossBeamCoordinate(PierIndexType pierIdx, Float64 Xpier) const override;
   Float64 ConvertCurbLineToPierCoordinate(const CPierData2& pierData, Float64 Xcl) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetXBeamShape(PierIndexType pierIdx, pgsTypes::Stage stage, Float64 Xxb) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetXBeamShape(const CPierData2& pierData, pgsTypes::Stage stage, Float64 Xxb) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetUpperXBeamShape(const CPierData2& pierData, Float64 Xxb) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetLowerXBeamShape(const CPierData2& pierData, Float64 Xxb) const override;
   void GetUpperXBeamDimensions(const CPierData2& pierData, Float64* pd, Float64* pw) const override;
   void GetUpperXBeamDimensions(PierIndexType pierIdx, Float64* pd, Float64* pw) const override;
   Float64 GetPierDepth(PierIndexType pierIdx, pgsTypes::Stage stage, Float64 xLoc) const override;
   Float64 GetPierDepth(const CPierData2& pierData, pgsTypes::Stage stage, Float64 xLoc) const override;
   pgsTypes::PierType GetPierType(const CPierData2& pierData) const override;
   pgsTypes::PierType GetPierType(PierIndexType pierIdx) const override;



// IMaterials
public:
   Float64 GetSegmentFc28(const CSegmentKey& segmentKey) const override;
   Float64 GetClosureJointFc28(const CSegmentKey& closureKey) const override;
   Float64 GetDeckFc28() const override;
   Float64 GetRailingSystemFc28(pgsTypes::TrafficBarrierOrientation orientation) const override;
   Float64 GetPierFc28(IndexType pierIdx) const override;
   Float64 GetLongitudinalJointFc28() const override;

   Float64 GetSegmentEc28(const CSegmentKey& segmentKey) const override;
   Float64 GetClosureJointEc28(const CSegmentKey& closureKey) const override;
   Float64 GetDeckEc28() const override;
   Float64 GetRailingSystemEc28(pgsTypes::TrafficBarrierOrientation orientation) const override;
   Float64 GetPierEc28(IndexType pierIdx) const override;
   Float64 GetLongitudinalJointEc28() const override;

   Float64 GetSegmentWeightDensity(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx) const override;
   Float64 GetClosureJointWeightDensity(const CClosureKey& closureKey,IntervalIndexType intervalIdx) const override;
   Float64 GetDeckWeightDensity(IndexType castingRegionIdx,IntervalIndexType intervalIdx) const override;
   Float64 GetDiaphragmWeightDensity(IntervalIndexType intervalIdx) const override;
   Float64 GetRailingSystemWeightDensity(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx) const override;
   Float64 GetLongitudinalJointWeightDensity(IntervalIndexType intervalIdx) const override;

   Float64 GetSegmentConcreteAge(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   Float64 GetClosureJointConcreteAge(const CSegmentKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   Float64 GetDeckConcreteAge(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   Float64 GetRailingSystemAge(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   Float64 GetLongitudinalJointConcreteAge(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType) const override;

   Float64 GetSegmentFc(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   Float64 GetClosureJointFc(const CClosureKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   Float64 GetDeckFc(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   Float64 GetRailingSystemFc(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   Float64 GetLongitudinalJointFc(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType = pgsTypes::Middle) const override;

   Float64 GetSegmentDesignFc(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx) const override;
   Float64 GetClosureJointDesignFc(const CSegmentKey& closureKey,IntervalIndexType intervalIdx) const override;
   Float64 GetDeckDesignFc(IntervalIndexType intervalIdx) const override;

   Float64 GetSegmentEc(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle, const GDRCONFIG* pConfig = nullptr) const override;
   std::pair<Float64,bool> GetSegmentEc(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,const GDRCONFIG* pConfig) const override;
   Float64 GetClosureJointEc(const CClosureKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   std::pair<Float64, bool> GetClosureJointEc(const CClosureKey& closureKey,IntervalIndexType intervalIdx,Float64 trialFc) const override;
   Float64 GetDeckEc(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   Float64 GetRailingSystemEc(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   Float64 GetLongitudinalJointEc(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType = pgsTypes::Middle) const override;

   Float64 GetSegmentLambda(const CSegmentKey& segmentKey) const override;
   Float64 GetClosureJointLambda(const CClosureKey& closureKey) const override;
   Float64 GetDeckLambda() const override;
   Float64 GetRailingSystemLambda(pgsTypes::TrafficBarrierOrientation orientation) const override;
   Float64 GetLongitudinalJointLambda() const override;

   Float64 GetSegmentFlexureFr(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   Float64 GetSegmentShearFr(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   Float64 GetClosureJointFlexureFr(const CClosureKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   Float64 GetClosureJointShearFr(const CClosureKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   Float64 GetDeckFlexureFr(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   Float64 GetDeckShearFr(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType=pgsTypes::Middle) const override;
   Float64 GetLongitudinalJointFlexureFr(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType = pgsTypes::Middle) const override;
   Float64 GetLongitudinalJointShearFr(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType = pgsTypes::Middle) const override;

   Float64 GetSegmentAgingCoefficient(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx) const override;
   Float64 GetClosureJointAgingCoefficient(const CClosureKey& closureKey,IntervalIndexType intervalIdx) const override;
   Float64 GetDeckAgingCoefficient(IndexType castingRegionIdx, IntervalIndexType intervalIdx) const override;
   Float64 GetRailingSystemAgingCoefficient(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx) const override;
   Float64 GetLongitudinalJointAgingCoefficient(IntervalIndexType intervalIdx) const override;

   Float64 GetSegmentAgeAdjustedEc(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx) const override;
   Float64 GetClosureJointAgeAdjustedEc(const CClosureKey& closureKey,IntervalIndexType intervalIdx) const override;
   Float64 GetDeckAgeAdjustedEc(IndexType castingRegionIdx, IntervalIndexType intervalIdx) const override;
   Float64 GetRailingSystemAgeAdjustedEc(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx) const override;
   Float64 GetLongitudinalJointAgeAdjustedEc(IntervalIndexType intervalIdx) const override;

   Float64 GetTotalSegmentFreeShrinkageStrain(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType time) const override;
   Float64 GetTotalClosureJointFreeShrinkageStrain(const CClosureKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType time) const override;
   Float64 GetTotalDeckFreeShrinkageStrain(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType time) const override;
   Float64 GetTotalRailingSystemFreeShrinakgeStrain(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   Float64 GetTotalLongitudinalJointFreeShrinkageStrain(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType time) const override;

   std::unique_ptr<WBFL::Materials::ConcreteBaseShrinkageDetails> GetTotalSegmentFreeShrinkageStrainDetails(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType time) const override;
   std::unique_ptr<WBFL::Materials::ConcreteBaseShrinkageDetails> GetTotalClosureJointFreeShrinkageStrainDetails(const CClosureKey& closureKey,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType time) const override;
   std::unique_ptr<WBFL::Materials::ConcreteBaseShrinkageDetails> GetTotalDeckFreeShrinkageStrainDetails(IndexType castingRegionIdx, IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType time) const override;
   std::unique_ptr<WBFL::Materials::ConcreteBaseShrinkageDetails> GetTotalRailingSystemFreeShrinakgeStrainDetails(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   std::unique_ptr<WBFL::Materials::ConcreteBaseShrinkageDetails> GetTotalLongitudinalJointFreeShrinkageStrainDetails(IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType time) const override;

   Float64 GetIncrementalSegmentFreeShrinkageStrain(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx) const override;
   Float64 GetIncrementalClosureJointFreeShrinkageStrain(const CClosureKey& closureKey,IntervalIndexType intervalIdx) const override;
   Float64 GetIncrementalDeckFreeShrinkageStrain(IndexType castingRegionIdx, IntervalIndexType intervalIdx) const override;
   Float64 GetIncrementalRailingSystemFreeShrinakgeStrain(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx) const override;
   Float64 GetIncrementalLongitudinalJointFreeShrinkageStrain(IntervalIndexType intervalIdx) const override;

   INCREMENTALSHRINKAGEDETAILS GetIncrementalSegmentFreeShrinkageStrainDetails(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx) const override;
   INCREMENTALSHRINKAGEDETAILS GetIncrementalClosureJointFreeShrinkageStrainDetails(const CClosureKey& closureKey,IntervalIndexType intervalIdx) const override;
   INCREMENTALSHRINKAGEDETAILS GetIncrementalDeckFreeShrinkageStrainDetails(IndexType castingRegionIdx, IntervalIndexType intervalIdx) const override;
   INCREMENTALSHRINKAGEDETAILS GetIncrementalRailingSystemFreeShrinakgeStrainDetails(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx) const override;
   INCREMENTALSHRINKAGEDETAILS GetIncrementalLongitudinalJointFreeShrinkageStrainDetails(IntervalIndexType intervalIdx) const override;

   Float64 GetSegmentAutogenousShrinkage(const CSegmentKey& segmentKey) const override;
   Float64 GetClosureJointAutogenousShrinkage(const CClosureKey& closureKey) const override;
   Float64 GetDeckAutogenousShrinkage() const override;

   Float64 GetSegmentCreepCoefficient(const CSegmentKey& segmentKey,IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   Float64 GetClosureJointCreepCoefficient(const CClosureKey& closureKey,IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   Float64 GetDeckCreepCoefficient(IndexType castingRegionIdx, IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   Float64 GetRailingSystemCreepCoefficient(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType,IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType) const override;
   Float64 GetLongitudinalJointCreepCoefficient(IntervalIndexType loadingIntervalIdx, pgsTypes::IntervalTimeType loadingTimeType, IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType) const override;

   std::unique_ptr<WBFL::Materials::ConcreteBaseCreepDetails> GetSegmentCreepCoefficientDetails(const CSegmentKey& segmentKey,IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   std::unique_ptr<WBFL::Materials::ConcreteBaseCreepDetails> GetClosureJointCreepCoefficientDetails(const CClosureKey& closureKey,IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   std::unique_ptr<WBFL::Materials::ConcreteBaseCreepDetails> GetDeckCreepCoefficientDetails(IndexType castingRegionIdx, IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   std::unique_ptr<WBFL::Materials::ConcreteBaseCreepDetails> GetRailingSystemCreepCoefficientDetails(pgsTypes::TrafficBarrierOrientation orientation,IntervalIndexType loadingIntervalIdx,pgsTypes::IntervalTimeType loadingTimeType,IntervalIndexType intervalIdx,pgsTypes::IntervalTimeType timeType) const override;
   std::unique_ptr<WBFL::Materials::ConcreteBaseCreepDetails> GetLongitudinalJointCreepCoefficientDetails(IntervalIndexType loadingIntervalIdx, pgsTypes::IntervalTimeType loadingTimeType, IntervalIndexType intervalIdx, pgsTypes::IntervalTimeType timeType) const override;

   pgsTypes::ConcreteType GetSegmentConcreteType(const CSegmentKey& segmentKey) const override;
   bool DoesSegmentConcreteHaveAggSplittingStrength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentConcreteAggSplittingStrength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentStrengthDensity(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentMaxAggrSize(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentConcreteFiberLength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentEccK1(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentEccK2(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentCreepK1(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentCreepK2(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentShrinkageK1(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentShrinkageK2(const CSegmentKey& segmentKey) const override;
   const std::unique_ptr<WBFL::Materials::ConcreteBase>& GetSegmentConcrete(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentConcreteFirstCrackingStrength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentConcreteInitialEffectiveCrackingStrength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentConcreteDesignEffectiveCrackingStrength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentConcreteCrackLocalizationStrength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentConcreteCrackLocalizationStrain(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentConcreteFiberOrientationReductionFactor(const CSegmentKey& segmentKey) const override;

   pgsTypes::ConcreteType GetClosureJointConcreteType(const CClosureKey& closureKey) const override;
   bool DoesClosureJointConcreteHaveAggSplittingStrength(const CClosureKey& closureKey) const override;
   Float64 GetClosureJointConcreteAggSplittingStrength(const CClosureKey& closureKey) const override;
   Float64 GetClosureJointStrengthDensity(const CClosureKey& closureKey) const override;
   Float64 GetClosureJointMaxAggrSize(const CClosureKey& closureKey) const override;
   Float64 GetClosureJointConcreteFiberLength(const CClosureKey& closureKey) const override;
   Float64 GetClosureJointEccK1(const CClosureKey& closureKey) const override;
   Float64 GetClosureJointEccK2(const CClosureKey& closureKey) const override;
   Float64 GetClosureJointCreepK1(const CClosureKey& closureKey) const override;
   Float64 GetClosureJointCreepK2(const CClosureKey& closureKey) const override;
   Float64 GetClosureJointShrinkageK1(const CClosureKey& closureKey) const override;
   Float64 GetClosureJointShrinkageK2(const CClosureKey& closureKey) const override;
   const std::unique_ptr<WBFL::Materials::ConcreteBase>& GetClosureJointConcrete(const CClosureKey& closureKey) const override;

   pgsTypes::ConcreteType GetDeckConcreteType() const override;
   bool DoesDeckConcreteHaveAggSplittingStrength() const override;
   Float64 GetDeckConcreteAggSplittingStrength() const override;
   Float64 GetDeckMaxAggrSize() const override;
   Float64 GetDeckStrengthDensity() const override;
   Float64 GetDeckEccK1() const override;
   Float64 GetDeckEccK2() const override;
   Float64 GetDeckCreepK1() const override;
   Float64 GetDeckCreepK2() const override;
   Float64 GetDeckShrinkageK1() const override;
   Float64 GetDeckShrinkageK2() const override;
   const std::unique_ptr<WBFL::Materials::ConcreteBase>& GetDeckConcrete(IndexType castingRegionIdx) const override;


   pgsTypes::ConcreteType GetLongitudinalJointConcreteType() const override;
   bool DoesLongitudinalJointConcreteHaveAggSplittingStrength() const override;
   Float64 GetLongitudinalJointConcreteAggSplittingStrength() const override;
   Float64 GetLongitudinalJointStrengthDensity() const override;
   Float64 GetLongitudinalJointMaxAggrSize() const override;
   Float64 GetLongitudinalJointEccK1() const override;
   Float64 GetLongitudinalJointEccK2() const override;
   Float64 GetLongitudinalJointCreepK1() const override;
   Float64 GetLongitudinalJointCreepK2() const override;
   Float64 GetLongitudinalJointShrinkageK1() const override;
   Float64 GetLongitudinalJointShrinkageK2() const override;
   const std::unique_ptr<WBFL::Materials::ConcreteBase>& GetLongitudinalJointConcrete() const override;

   const WBFL::Materials::PsStrand* GetStrandMaterial(const CSegmentKey& segmentKey,pgsTypes::StrandType strandType) const override;
   Float64 GetIncrementalStrandRelaxation(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,Float64 fpso,pgsTypes::StrandType strandType) const override;
   INCREMENTALRELAXATIONDETAILS GetIncrementalStrandRelaxationDetails(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,Float64 fpso,pgsTypes::StrandType strandType) const override;
   const WBFL::Materials::PsStrand* GetGirderTendonMaterial(const CGirderKey& girderKey) const override;
   Float64 GetGirderTendonIncrementalRelaxation(const CGirderKey& girderKey,DuctIndexType ductIdx,IntervalIndexType intervalIdx,Float64 fpso) const override;
   INCREMENTALRELAXATIONDETAILS GetGirderTendonIncrementalRelaxationDetails(const CGirderKey& girderKey,DuctIndexType ductIdx,IntervalIndexType intervalIdx,Float64 fpso) const override;
   const WBFL::Materials::PsStrand* GetSegmentTendonMaterial(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentTendonIncrementalRelaxation(const CSegmentKey& segmentKey, DuctIndexType ductIdx, IntervalIndexType intervalIdx, Float64 fpso) const override;
   INCREMENTALRELAXATIONDETAILS GetSegmentTendonIncrementalRelaxationDetails(const CSegmentKey& segmentKey, DuctIndexType ductIdx, IntervalIndexType intervalIdx, Float64 fpso) const override;
   void GetSegmentLongitudinalRebarProperties(const CSegmentKey& segmentKey,Float64* pE,Float64 *pFy,Float64* pFu) const override;
   std::_tstring GetSegmentLongitudinalRebarName(const CSegmentKey& segmentKey) const override;
   void GetSegmentLongitudinalRebarMaterial(const CSegmentKey& segmentKey,WBFL::Materials::Rebar::Type* pType,WBFL::Materials::Rebar::Grade* pGrade) const override;
   void GetClosureJointLongitudinalRebarProperties(const CClosureKey& closureKey,Float64* pE,Float64 *pFy,Float64* pFu) const override;
   std::_tstring GetClosureJointLongitudinalRebarName(const CClosureKey& closureKey) const override;
   void GetClosureJointLongitudinalRebarMaterial(const CClosureKey& closureKey,WBFL::Materials::Rebar::Type* pType,WBFL::Materials::Rebar::Grade* pGrade) const override;
   void GetSegmentTransverseRebarProperties(const CSegmentKey& segmentKey,Float64* pE,Float64 *pFy,Float64* pFu) const override;
   void GetSegmentTransverseRebarMaterial(const CSegmentKey& segmentKey,WBFL::Materials::Rebar::Type* pType,WBFL::Materials::Rebar::Grade* pGrade) const override;
   std::_tstring GetSegmentTransverseRebarName(const CSegmentKey& segmentKey) const override;
   void GetClosureJointTransverseRebarProperties(const CClosureKey& closureKey,Float64* pE,Float64 *pFy,Float64* pFu) const override;
   void GetClosureJointTransverseRebarMaterial(const CClosureKey& closureKey,WBFL::Materials::Rebar::Type* pType,WBFL::Materials::Rebar::Grade* pGrade) const override;
   std::_tstring GetClosureJointTransverseRebarName(const CClosureKey& closureKey) const override;
   void GetDeckRebarProperties(Float64* pE,Float64 *pFy,Float64* pFu) const override;
   std::_tstring GetDeckRebarName() const override;
   void GetDeckRebarMaterial(WBFL::Materials::Rebar::Type* pType,WBFL::Materials::Rebar::Grade* pGrade) const override;
   Float64 GetFlexureModRupture(Float64 fc,pgsTypes::ConcreteType type) const override;
   Float64 GetShearModRupture(Float64 fc,pgsTypes::ConcreteType type) const override;
   Float64 GetSegmentFlexureFrCoefficient(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentShearFrCoefficient(const CSegmentKey& segmentKey) const override;
   Float64 GetClosureJointFlexureFrCoefficient(const CClosureKey& closureKey) const override;
   Float64 GetClosureJointShearFrCoefficient(const CClosureKey& closureKey) const override;
   Float64 GetEconc(pgsTypes::ConcreteType type, Float64 fc,Float64 density,Float64 K1,Float64 K2) const override;
   bool HasUHPC() const override;

// ILongRebarGeometry
public:
   WBFL::GenericBridge::RebarSection GetRebars(const pgsPointOfInterest& poi) const override;
   Float64 GetAsBottomHalf(const pgsPointOfInterest& poi,bool bDevAdjust) const override;
   Float64 GetAsTopHalf(const pgsPointOfInterest& poi,bool bDevAdjust) const override;
   Float64 GetAsGirderTopHalf(const pgsPointOfInterest& poi,bool bDevAdjust) const override;
   Float64 GetAsDeckTopHalf(const pgsPointOfInterest& poi,bool bDevAdjust) const override;
   Float64 GetDevLengthFactor(const pgsPointOfInterest& poi,const WBFL::GenericBridge::RebarInSection& bar) const override;
   Float64 GetDevLengthFactor(const pgsPointOfInterest& poi,const WBFL::GenericBridge::RebarInSection& bar, pgsTypes::ConcreteType type, Float64 fc, bool isFct, Float64 Fct) const override;
   Float64 GetPPRTopHalf(const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetPPRBottomHalf(const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetCoverTopMat() const override;
   Float64 GetTopMatLocation(const pgsPointOfInterest& poi,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory) const override;
   Float64 GetAsTopMat(const pgsPointOfInterest& poi,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory) const override;
   Float64 GetCoverBottomMat() const override;
   Float64 GetBottomMatLocation(const pgsPointOfInterest& poi,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory) const override;
   Float64 GetAsBottomMat(const pgsPointOfInterest& poi,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory) const override;
   void GetDeckReinforcing(const pgsPointOfInterest& poi,pgsTypes::DeckRebarMatType matType,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory,bool bAdjForDevLength,Float64* pAs,Float64* pYb) const override;
   const WBFL::GenericBridge::RebarLayout& GetRebarLayout(const CSegmentKey& segmentKey) const override;
   const WBFL::GenericBridge::RebarLayout& GetClosureJointRebarLayout(const CClosureKey& closureKey) const override;
   WBFL::LRFD::REBARDEVLENGTHDETAILS GetSegmentRebarDevelopmentLengthDetails(const CSegmentKey& segmentKey, const WBFL::GenericBridge::RebarRow& row, pgsTypes::ConcreteType type, Float64 fc, bool isFct, Float64 Fct, bool bEpoxyCoated, bool bMeetsCoverRequirements) const override;
   WBFL::LRFD::REBARDEVLENGTHDETAILS GetDeckRebarDevelopmentLengthDetails(const WBFL::Materials::Rebar& rebar, pgsTypes::ConcreteType type, Float64 fc, bool isFct, Float64 Fct, bool bEpoxyCoated, bool bMeetsCoverRequirements) const override;
   bool IsAnchored(const pgsPointOfInterest& poi) const;

// IStirrupGeometry
public:
   bool AreStirrupZonesSymmetrical(const CSegmentKey& segmentKey) const override;

   ZoneIndexType GetPrimaryZoneCount(const CSegmentKey& segmentKey) const override;
   void GetPrimaryZoneBounds(const CSegmentKey& segmentKey, ZoneIndexType zone, Float64* start, Float64* end) const override;
   void GetPrimaryVertStirrupBarInfo(const CSegmentKey& segmentKey,ZoneIndexType zone, WBFL::Materials::Rebar::Size* pSize, Float64* pCount, Float64* pSpacing) const override;
   Float64 GetPrimaryHorizInterfaceBarCount(const CSegmentKey& segmentKey,ZoneIndexType zone) const override;
   WBFL::Materials::Rebar::Size GetPrimaryConfinementBarSize(const CSegmentKey& segmentKey,ZoneIndexType zone) const override;

   ZoneIndexType GetHorizInterfaceZoneCount(const CSegmentKey& segmentKey) const override;
   void GetHorizInterfaceZoneBounds(const CSegmentKey& segmentKey, ZoneIndexType zone, Float64* start, Float64* end) const override;
   void GetHorizInterfaceBarInfo(const CSegmentKey& segmentKey,ZoneIndexType zone, WBFL::Materials::Rebar::Size* pSize, Float64* pCount, Float64* pSpacing) const override;

   void GetAddSplittingBarInfo(const CSegmentKey& segmentKey, WBFL::Materials::Rebar::Size* pSize, Float64* pZoneLength, Float64* pnBars, Float64* pSpacing) const override;
   void GetAddConfinementBarInfo(const CSegmentKey& segmentKey, WBFL::Materials::Rebar::Size* pSize, Float64* pZoneLength, Float64* pSpacing) const override;

   Float64 GetVertStirrupAvs(const pgsPointOfInterest& poi, WBFL::Materials::Rebar::Size* pSize, Float64* pSingleBarArea, Float64* pCount, Float64* pSpacing) const override;
   Float64 GetVertStirrupBarNominalDiameter(const pgsPointOfInterest& poi) const override;
   Float64 GetAlpha(const pgsPointOfInterest& poi) const override; // stirrup angle=90 for vertical

   bool DoStirrupsEngageDeck(const CSegmentKey& segmentKey) const override;
   bool DoAllPrimaryStirrupsEngageDeck(const CSegmentKey& segmentKey) const override;
   Float64 GetPrimaryHorizInterfaceBarSpacing(const pgsPointOfInterest& poi) const override;
   Float64 GetPrimaryHorizInterfaceAvs(const pgsPointOfInterest& poi, WBFL::Materials::Rebar::Size* pSize, Float64* pSingleBarArea, Float64* pCount, Float64* pSpacing) const override;
   Float64 GetPrimaryHorizInterfaceBarCount(const pgsPointOfInterest& poi) const override;
   Float64 GetAdditionalHorizInterfaceBarSpacing(const pgsPointOfInterest& poi) const override;
   Float64 GetAdditionalHorizInterfaceAvs(const pgsPointOfInterest& poi, WBFL::Materials::Rebar::Size* pSize, Float64* pSingleBarArea, Float64* pCount, Float64* pSpacing) const override;
   Float64 GetAdditionalHorizInterfaceBarCount(const pgsPointOfInterest& poi) const override;

   Float64 GetSplittingAv(const CSegmentKey& segmentKey,Float64 start,Float64 end) const override;
   Float64 GetConfinementAv(const CSegmentKey& segmentKey,Float64 start,Float64 end) const override;

   void GetStartConfinementBarInfo(const CSegmentKey& segmentKey, Float64 requiredZoneLength, WBFL::Materials::Rebar::Size* pSize, Float64* pProvidedZoneLength, Float64* pSpacing) const override;
   void GetEndConfinementBarInfo(  const CSegmentKey& segmentKey, Float64 requiredZoneLength, WBFL::Materials::Rebar::Size* pSize, Float64* pProvidedZoneLength, Float64* pSpacing) const override;

   bool AreStirrupZoneLengthsCompatible(const CGirderKey& girderKey) const override;

// IStrandGeometry
public:
   WBFL::Geometry::Point2d GetStrandCG(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bIncTemp, const GDRCONFIG* pConfig = nullptr) const override;
   WBFL::Geometry::Point2d GetStrandCG(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig = nullptr) const override;

   WBFL::Geometry::Point2d GetEccentricity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bIncTemp, const GDRCONFIG* pConfig = nullptr) const override;
   WBFL::Geometry::Point2d GetEccentricity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig = nullptr) const override;
   WBFL::Geometry::Point2d GetEccentricity(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bIncTemp, const GDRCONFIG* pConfig = nullptr) const override;
   WBFL::Geometry::Point2d GetEccentricity(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig = nullptr) const override;

   std::vector<WBFL::Geometry::Point2d> GetStrandProfile(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType, StrandIndexType strandIdx) const override;
   std::vector<WBFL::Geometry::Point2d> GetStrandProfile(const CPrecastSegmentData* pSegment, const CStrandData* pStrands,pgsTypes::StrandType strandType, StrandIndexType strandIdx) const override;
   std::vector<WBFL::Geometry::Point2d> GetStrandCGProfile(const CSegmentKey& segmentKey, bool bIncTemp) const override;

   Float64 GetMaxStrandSlope(const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetMaxStrandSlope(const CSegmentKey& segmentKey) const override;

   Float64 GetAvgStrandSlope(const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;

   Float64 GetApsTopHalf(const pgsPointOfInterest& poi, DevelopmentAdjustmentType devAdjust, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetApsBottomHalf(const pgsPointOfInterest& poi,DevelopmentAdjustmentType devAdjust, const GDRCONFIG* pConfig = nullptr) const override;

   Float64 GetXferApsTopHalf(const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetXferApsBottomHalf(const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;


   StrandIndexType GetNumStrandsBottomHalf(const pgsPointOfInterest& poi, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig = nullptr) const override;

   StrandIndexType GetStrandCount(const CSegmentKey& segmentKey,pgsTypes::StrandType type,const GDRCONFIG* pConfig=nullptr) const override;
   std::pair<StrandIndexType, StrandIndexType> GetStrandCount(const pgsPointOfInterest& poi, IntervalIndexType intervalIdx, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig) const override;
   StrandIndexType GetMaxStrands(const CSegmentKey& segmentKey,pgsTypes::StrandType type) const override;
   StrandIndexType GetMaxStrands(LPCTSTR strGirderName,pgsTypes::StrandType type) const override;

   Float64 GetStrandArea(const pgsPointOfInterest& poi,IntervalIndexType intervalIdx,pgsTypes::StrandType strandType, const GDRCONFIG* pConfig = nullptr) const override;

   Float64 GetPjack(const CSegmentKey& segmentKey,pgsTypes::StrandType type, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetPjack(const CSegmentKey& segmentKey,bool bIncTemp) const override;
   Float64 GetJackingStress(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig = nullptr) const override;
   WBFL::Geometry::Point2d GetStrandPosition(const pgsPointOfInterest& poi, StrandIndexType strandIdx,pgsTypes::StrandType type) const override;
   std::vector<WBFL::Geometry::Point2d> GetStrandPositions(const pgsPointOfInterest& poi, pgsTypes::StrandType type) const override;
   WBFL::Geometry::Point2d GetStrandPositionEx(const pgsPointOfInterest& poi, StrandIndexType strandIdx,pgsTypes::StrandType type, const PRESTRESSCONFIG& rconfig) const override;
   std::vector<WBFL::Geometry::Point2d> GetStrandPositionsEx(const pgsPointOfInterest& poi,const PRESTRESSCONFIG& rconfig, pgsTypes::StrandType type) const override;
   std::vector<WBFL::Geometry::Point2d> GetStrandPositionsEx(LPCTSTR strGirderName, Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const PRESTRESSCONFIG& rconfig, pgsTypes::StrandType type,pgsTypes::MemberEndType endType) const override;

   // Harped strands can be forced to be straight along their length
   bool GetAreHarpedStrandsForcedStraight(const CSegmentKey& segmentKey) const override;

   void GetHarpedStrandControlHeights(const CSegmentKey& segmentKey,Float64* pHgStart,Float64* pHgHp1,Float64* pHgHp2,Float64* pHgEnd) const override;

   // harped offsets are measured from original strand locations in strand grid
   void GetHarpStrandOffsets(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,Float64* pOffsetEnd,Float64* pOffsetHp) const override;

   void GetHarpedEndOffsetBounds(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,Float64* DownwardOffset, Float64* UpwardOffset) const override;
   void GetHarpedEndOffsetBoundsEx(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,StrandIndexType Nh, Float64* DownwardOffset, Float64* UpwardOffset) const override;
   void GetHarpedEndOffsetBoundsEx(LPCTSTR strGirderName, pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType,Float64 HgStart, Float64 HgHp1, Float64 HgHp2, Float64 HgEnd, const ConfigStrandFillVector& rHarpedFillArray, Float64* DownwardOffset, Float64* UpwardOffset) const override;
   void GetHarpedHpOffsetBounds(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,Float64* DownwardOffset, Float64* UpwardOffset) const override;
   void GetHarpedHpOffsetBoundsEx(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,StrandIndexType Nh, Float64* DownwardOffset, Float64* UpwardOffset) const override;
   void GetHarpedHpOffsetBoundsEx(LPCTSTR strGirderName, pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType, Float64 HgStart, Float64 HgHp1, Float64 HgHp2, Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, Float64* DownwardOffset, Float64* UpwardOffset) const override;

   Float64 GetHarpedEndOffsetIncrement(const CSegmentKey& segmentKey) const override;
   Float64 GetHarpedHpOffsetIncrement(const CSegmentKey& segmentKey) const override;
   Float64 GetHarpedEndOffsetIncrement(LPCTSTR strGirderName,pgsTypes::AdjustableStrandType adjType) const override;
   Float64 GetHarpedHpOffsetIncrement(LPCTSTR strGirderName,pgsTypes::AdjustableStrandType adjType) const override;

   void GetHarpingPointLocations(const CSegmentKey& segmentKey,Float64* lhp,Float64* rhp) const override;
   void GetHarpingPointLocations(const CSegmentKey& segmentKey,Float64* pX1,Float64* pX2,Float64* pX3,Float64* pX4) const override;
   void GetHighestHarpedStrandLocationEnds(const CSegmentKey& segmentKey,Float64* pElevation) const override;
   void GetHighestHarpedStrandLocationHPs(const CSegmentKey& segmentKey,Float64* pElevation) const override;
   IndexType GetNumHarpPoints(const CSegmentKey& segmentKey) const override;

   StrandIndexType GetMaxNumPermanentStrands(const CSegmentKey& segmentKey) const override;
   StrandIndexType GetMaxNumPermanentStrands(LPCTSTR strGirderName) const override;
   std::optional<PermanentStrandCount> ComputeNumPermanentStrands(StrandIndexType totalPermanent,const CSegmentKey& segmentKey) const override;
   std::optional<PermanentStrandCount> ComputeNumPermanentStrands(StrandIndexType totalPermanent,LPCTSTR strGirderName) const override;
   StrandIndexType GetNextNumPermanentStrands(const CSegmentKey& segmentKey,StrandIndexType curNum) const override;
   StrandIndexType GetNextNumPermanentStrands(LPCTSTR strGirderName,StrandIndexType curNum) const override;
   StrandIndexType GetPreviousNumPermanentStrands(const CSegmentKey& segmentKey,StrandIndexType curNum) const override;
   StrandIndexType GetPreviousNumPermanentStrands(LPCTSTR strGirderName,StrandIndexType curNum) const override;
   std::vector<StrandIndexType> ComputePermanentStrandIndices(const CSegmentKey& segmentKey, pgsTypes::StrandType strType) const override;
   std::vector<StrandIndexType> ComputePermanentStrandIndices(LPCTSTR strGirderName,const PRESTRESSCONFIG& rconfig, pgsTypes::StrandType strType) const override;


   bool IsValidNumStrands(const CSegmentKey& segmentKey,pgsTypes::StrandType type,StrandIndexType curNum) const override;
   bool IsValidNumStrands(LPCTSTR strGirderName,pgsTypes::StrandType type,StrandIndexType curNum) const override;
   StrandIndexType GetNextNumStrands(const CSegmentKey& segmentKey,pgsTypes::StrandType type,StrandIndexType curNum) const override;
   StrandIndexType GetNextNumStrands(LPCTSTR strGirderName,pgsTypes::StrandType type,StrandIndexType curNum) const override;
   StrandIndexType GetPrevNumStrands(const CSegmentKey& segmentKey,pgsTypes::StrandType type,StrandIndexType curNum) const override;
   StrandIndexType GetPrevNumStrands(LPCTSTR strGirderName,pgsTypes::StrandType type,StrandIndexType curNum) const override;

   StrandIndexType GetNumExtendedStrands(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,pgsTypes::StrandType standType) const override;
   bool IsExtendedStrand(const CSegmentKey& segmentKey,pgsTypes::MemberEndType end,StrandIndexType strandIdx,pgsTypes::StrandType strandType,const GDRCONFIG* pConfig=nullptr) const override;
   bool IsExtendedStrand(const pgsPointOfInterest& poi,StrandIndexType strandIdx,pgsTypes::StrandType strandType,const GDRCONFIG* pConfig=nullptr) const override;

   ConfigStrandFillVector ComputeStrandFill(const CSegmentKey& segmentKey,pgsTypes::StrandType type,StrandIndexType Ns) const override;
   ConfigStrandFillVector ComputeStrandFill(LPCTSTR strGirderName,pgsTypes::StrandType type,StrandIndexType Ns) const override;

   GridIndexType SequentialFillToGridFill(LPCTSTR strGirderName,pgsTypes::StrandType type,StrandIndexType StrandNo) const override;
   void GridFillToSequentialFill(LPCTSTR strGirderName,pgsTypes::StrandType type,GridIndexType gridIdx, StrandIndexType* pStrandNo1, StrandIndexType* pStrandNo2) const override;
   void GridPositionToStrandPosition(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType, GridIndexType gridIdx, StrandIndexType* pStrandNo1, StrandIndexType* pStrandNo2) const override;

   std::optional<BondedRegion> GetBondedRegion(const CSegmentKey& segmentKey,StrandIndexType strandIdx,pgsTypes::StrandType strandType,const GDRCONFIG* pConfig) const override;
   bool IsStrandDebonded(const pgsPointOfInterest& poi,StrandIndexType strandIdx,pgsTypes::StrandType strandType, const GDRCONFIG* pConfig=nullptr) const override;
   StrandIndexType GetNumDebondedStrands(const CSegmentKey& segmentKey,pgsTypes::StrandType strandType, pgsTypes::DebondMemberEndType end, const GDRCONFIG* pConfig=nullptr) const override;
   RowIndexType GetNumRowsWithStrand(const pgsPointOfInterest& poi,pgsTypes::StrandType strandType ) const override;
   StrandIndexType GetNumStrandInRow(const pgsPointOfInterest& poi,RowIndexType rowIdx,pgsTypes::StrandType strandType ) const override;
   std::vector<StrandIndexType> GetStrandsInRow(const pgsPointOfInterest& poi, RowIndexType rowIdx, pgsTypes::StrandType strandType ) const override;
   StrandIndexType GetNumDebondedStrandsInRow(const pgsPointOfInterest& poi,RowIndexType rowIdx,pgsTypes::StrandType strandType ) const override;
   bool IsExteriorStrandDebondedInRow(const pgsPointOfInterest& poi,RowIndexType rowIdx,pgsTypes::StrandType strandType) const override;
   bool IsExteriorWebStrandDebondedInRow(const pgsPointOfInterest& poi, WebIndexType webIdx, RowIndexType rowIdx, pgsTypes::StrandType strandType) const override;
   Float64 GetUnadjustedStrandRowElevation(const pgsPointOfInterest& poi,RowIndexType rowIdx,pgsTypes::StrandType strandType ) const override;
   bool HasDebonding(const CSegmentKey& segmentKey,const GDRCONFIG* pConfig=nullptr) const override;
   bool IsDebondingSymmetric(const CSegmentKey& segmentKey, const GDRCONFIG* pConfig=nullptr) const override;

   RowIndexType GetNumRowsWithStrand(const pgsPointOfInterest& poi,StrandIndexType nStrands,pgsTypes::StrandType strandType ) const override;
   StrandIndexType GetNumStrandInRow(const pgsPointOfInterest& poi,StrandIndexType nStrands,RowIndexType rowIdx,pgsTypes::StrandType strandType ) const override;
   std::vector<StrandIndexType> GetStrandsInRow(const pgsPointOfInterest& poi,StrandIndexType nStrands,RowIndexType rowIdx, pgsTypes::StrandType strandType ) const override;

   Float64 GetDebondSection(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,SectionIndexType sectionIdx,pgsTypes::StrandType strandType) const override;
   SectionIndexType GetNumDebondSections(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,pgsTypes::StrandType strandType) const override;
   StrandIndexType GetNumDebondedStrandsAtSection(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,SectionIndexType sectionIdx,pgsTypes::StrandType strandType) const override;
   StrandIndexType GetNumBondedStrandsAtSection(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,SectionIndexType sectionIdx,pgsTypes::StrandType strandType) const override;
   std::vector<StrandIndexType> GetDebondedStrandsAtSection(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,SectionIndexType sectionIdx,pgsTypes::StrandType strandType) const override;

   bool CanDebondStrands(const CSegmentKey& segmentKey,pgsTypes::StrandType strandType) const override; // can debond any of the strands
   bool CanDebondStrands(LPCTSTR strGirderName,pgsTypes::StrandType strandType) const override;
   // returns long array of the same length as GetStrandPositions. 0==not debondable
   std::vector<bool> ListDebondableStrands(const CSegmentKey& segmentKey,const ConfigStrandFillVector& rFillArray,pgsTypes::StrandType strandType) const override;
   std::vector<bool> ListDebondableStrands(LPCTSTR strGirderName,const ConfigStrandFillVector& rFillArray,pgsTypes::StrandType strandType) const override; 

   std::vector<RowIndexType> GetRowsWithDebonding(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig) const override;
   IndexType GetDebondConfigurationCountByRow(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType, RowIndexType rowIdx, const GDRCONFIG* pConfig) const override;
   void GetDebondConfigurationByRow(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType, RowIndexType rowIdx, IndexType configIdx, const GDRCONFIG* pConfig, Float64* pXstart, Float64* pLstrand, Float64* pCgX, Float64* pCgY, StrandIndexType* pnStrands) const override;

   std::vector<WBFL::Geometry::Rect2d> GetWebWidthProjectionsForDebonding(const CSegmentKey& segmentKey, pgsTypes::MemberEndType endType, Float64* pfraDebonded, Float64* pBottomFlangeToWebWidthRatio) const override;
   std::vector<WBFL::Geometry::Rect2d> GetWebWidthProjectionsForDebonding(const pgsPointOfInterest& poi, bool bAlwaysReturnWebRegions, Float64* pFraDebonded, Float64* pBottomFlangeToWebWidthRatio) const override;
   std::vector<WBFL::Geometry::Rect2d> GetWebWidthProjections(const pgsPointOfInterest& poi) const override;

   Float64 ComputeAbsoluteHarpedOffsetEnd(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 offset) const override;
   Float64 ComputeAbsoluteHarpedOffsetEnd(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType,Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 offset) const override;
   Float64 ComputeHarpedOffsetFromAbsoluteEnd(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 absoluteOffset) const override;
   Float64 ComputeHarpedOffsetFromAbsoluteEnd(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType,Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 absoluteOffset) const override;
   Float64 ComputeAbsoluteHarpedOffsetHp(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 offset) const override;
   Float64 ComputeAbsoluteHarpedOffsetHp(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType,Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 offset) const override;
   Float64 ComputeHarpedOffsetFromAbsoluteHp(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 absoluteOffset) const override;
   Float64 ComputeHarpedOffsetFromAbsoluteHp(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType,Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64 absoluteOffset) const override;
   void ComputeValidHarpedOffsetForMeasurementTypeEnd(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64* lowRange, Float64* highRange) const override;
   void ComputeValidHarpedOffsetForMeasurementTypeEnd(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType,Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64* lowRange, Float64* highRange) const override;
   void ComputeValidHarpedOffsetForMeasurementTypeHp(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64* lowRange, Float64* highRange) const override;
   void ComputeValidHarpedOffsetForMeasurementTypeHp(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType,Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType measurementType, Float64* lowRange, Float64* highRange) const override;
   Float64 ConvertHarpedOffsetEnd(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType fromMeasurementType, Float64 offset, HarpedStrandOffsetType toMeasurementType) const override;
   Float64 ConvertHarpedOffsetEnd(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType,Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType fromMeasurementType, Float64 offset, HarpedStrandOffsetType toMeasurementType) const override;
   Float64 ConvertHarpedOffsetHp(const CSegmentKey& segmentKey,pgsTypes::MemberEndType endType,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType fromMeasurementType, Float64 offset, HarpedStrandOffsetType toMeasurementType) const override;
   Float64 ConvertHarpedOffsetHp(LPCTSTR strGirderName,pgsTypes::MemberEndType endType,pgsTypes::AdjustableStrandType adjType,Float64 HgStart,Float64 HgHp1,Float64 HgHp2,Float64 HgEnd,const ConfigStrandFillVector& rHarpedFillArray, HarpedStrandOffsetType fromMeasurementType, Float64 offset, HarpedStrandOffsetType toMeasurementType) const override;

   pgsTypes::TTSUsage GetTemporaryStrandUsage(const CSegmentKey& segmentKey, const GDRCONFIG* pConfig = nullptr) const override;

   void ResolveHarpPointLocations(const CPrecastSegmentData* pSegment, const CStrandData* pStrands, std::array<Float64, 4>& Xhp) const override;
   void ResolveStrandRowElevations(const CPrecastSegmentData* pSegment, const CStrandData* pStrands, const CStrandRow& strandRow, std::array<Float64, 4>& Xhp, std::array<Float64, 4>& Y) const override;

// IPointOfInterest
public:
   void GetPointsOfInterest(const CSegmentKey& segmentKey,PoiList* pPoiList) const override;
   void GetPointsOfInterest(Float64 station,const std::optional<WBFL::COGO::Direction>& direction, std::vector<pgsPointOfInterest>* pvPoi) const override;
   void GetPointsOfInterest(const CSegmentKey& segmentKey,PoiAttributeType attrib, PoiList* pPoiList,Uint32 mode = POIFIND_OR) const override;
   void GetPointsOfInterest(const CSpanKey& spanKey, PoiList* pPoiList) const override;
   void GetPointsOfInterest(const CSpanKey& spanKey,PoiAttributeType attrib, PoiList* pPoiList,Uint32 mode = POIFIND_OR) const override;
   void MergePoiLists(const PoiList& list1, const PoiList& list2, PoiList* pPoiList) const override;
   void SortPoiList(PoiList* pPoiList) const override;
   const pgsPointOfInterest& GetPointOfInterest(PoiIDType poiID) const override;
   pgsPointOfInterest GetPointOfInterest(const CSegmentKey& segmentKey,Float64 Xs) const override;
   std::optional<pgsPointOfInterest> GetPointOfInterest(const CSegmentKey& segmentKey,Float64 station,const std::optional<WBFL::COGO::Direction>& direction) const override;
   void GetCriticalSections(pgsTypes::LimitState ls,const CGirderKey& girderKey, PoiList* pPoiList) const override;
   void GetCriticalSections(pgsTypes::LimitState ls,const CGirderKey& girderKey,const GDRCONFIG& config, std::vector<pgsPointOfInterest>* pvPoi) const override;
   std::optional<pgsPointOfInterest> GetPointOfInterest(const CGirderKey& girderKey,Float64 station,const std::optional<WBFL::COGO::Direction>& direction,bool bProjectSegmentEnds) const override;
   const pgsPointOfInterest& GetNearestPointOfInterest(const CSegmentKey& segmentKey,Float64 Xs) const override;
   const pgsPointOfInterest& GetPrevPointOfInterest(PoiIDType poiID,PoiAttributeType attrib = 0,Uint32 mode = POIFIND_OR) const override;
   const pgsPointOfInterest& GetNextPointOfInterest(PoiIDType poiID,PoiAttributeType attrib = 0,Uint32 mode = POIFIND_OR) const override;
   pgsPointOfInterest GetPierPointOfInterest(const CGirderKey& girderKey,PierIndexType pierIdx) const override;
   pgsPointOfInterest GetTemporarySupportPointOfInterest(const CGirderKey& girderKey,SupportIndexType tsIdx) const override;
   void RemovePointsOfInterest(PoiList& vPoi,PoiAttributeType targetAttribute,PoiAttributeType exceptionAttribute) const override;
   void RemovePointsOfInterestOffGirder(PoiList& vPoi) const override;
   std::optional<CClosureKey> GetClosureJoint(const pgsPointOfInterest& poi) const override;
   bool IsOnSegment(const pgsPointOfInterest& poi) const override;
   bool IsOffSegment(const pgsPointOfInterest& poi) const override;
   bool IsOnGirder(const pgsPointOfInterest& poi) const override;
   bool IsInBoundaryPierDiaphragm(const pgsPointOfInterest& poi) const override;
   bool IsInCriticalSectionZone(const pgsPointOfInterest& poi,pgsTypes::LimitState limitState) const override;
   IndexType GetDeckCastingRegion(const pgsPointOfInterest& poi) const override;
   pgsPointOfInterest ConvertSpanPointToPoi(const CSpanKey& spanKey,Float64 Xspan) const override;
   void ConvertPoiToSpanPoint(const pgsPointOfInterest& poi,CSpanKey* pSpanKey,Float64* pXspan) const override;
   void ConvertSpanPointToSegmentCoordiante(const CSpanKey& spanKey,Float64 Xspan,CSegmentKey* pSegmentKey,Float64* pXs) const override;
   void ConvertSegmentCoordinateToSpanPoint(const CSegmentKey& segmentKey,Float64 Xs,CSpanKey* pSpanKey,Float64* pXspan) const override;
   void ConvertSpanPointToSegmentPathCoordiante(const CSpanKey& spanKey,Float64 Xspan,CSegmentKey* pSegmentKey,Float64* pXsp) const override;
   void ConvertSegmentPathCoordinateToSpanPoint(const CSegmentKey& sSegmentKey,Float64 Xsp,CSpanKey* pSpanKey,Float64* pXspan) const override;
   void GetPointsOfInterestInRange(Float64 xLeft, const pgsPointOfInterest& poi, Float64 xRight, PoiList* vPois) const override;
   PierIndexType GetPier(const pgsPointOfInterest& poi) const override;
   void GetDuctRange(const CGirderKey& girderKey, DuctIndexType ductIdx, const pgsPointOfInterest** ppEtartPoi, const pgsPointOfInterest** ppEndPoi) const override;
   void GroupBySegment(const PoiList& vPoi, std::list<PoiList>* pList) const override;
   void GroupByGirder(const PoiList& vPoi, std::list<PoiList>* pList) const override;
   void GetSegmentKeys(const PoiList& vPoi, std::vector<CSegmentKey>* pvSegments) const override;
   void GetSegmentKeys(const PoiList& vPoi,const CGirderKey& girderKey, std::vector<CSegmentKey>*pvSegments) const override;
   void GetGirderKeys(const PoiList& vPoi, std::vector<CGirderKey>* pvGirders) const override;
   Float64 ConvertPoiToSegmentPathCoordinate(const pgsPointOfInterest& poi) const override;
   pgsPointOfInterest ConvertSegmentPathCoordinateToPoi(const CSegmentKey& segmentKey,Float64 Xsp) const override;
   Float64 ConvertSegmentPathCoordinateToSegmentCoordinate(const CSegmentKey& segmentKey,Float64 Xsp) const override;
   Float64 ConvertSegmentCoordinateToGirderCoordinate(const CSegmentKey& segmentKey,Float64 Xs) const override;
   //void ConvertGirderCoordinateToSegmentCoordinate(const CGirderKey& girderKey,Float64 Xg,CSegmentKey* pSegmentKey,Float64* pXs) const override;
   Float64 ConvertSegmentCoordinateToGirderlineCoordinate(const CSegmentKey& segmentKey,Float64 Xs) const override;
   Float64 ConvertSegmentPathCoordinateToGirderPathCoordinate(const CSegmentKey& segmentKey,Float64 Xsp) const override;
   Float64 ConvertSegmentCoordinateToSegmentPathCoordinate(const CSegmentKey& segmentKey,Float64 Xs) const override;
   Float64 ConvertPoiToGirderCoordinate(const pgsPointOfInterest& poi) const override;
   pgsPointOfInterest ConvertGirderCoordinateToPoi(const CGirderKey& girderKey,Float64 Xg) const override;
   Float64 ConvertPoiToGirderPathCoordinate(const pgsPointOfInterest& poi) const override;
   pgsPointOfInterest ConvertGirderPathCoordinateToPoi(const CGirderKey& girderKey,Float64 Xgp) const override;
   Float64 ConvertGirderCoordinateToGirderPathCoordinate(const CGirderKey& girderKey,Float64 Xg) const override;
   Float64 ConvertGirderPathCoordinateToGirderCoordinate(const CGirderKey& girderKey,Float64 Xgp) const override;
   Float64 ConvertGirderPathCoordinateToGirderlineCoordinate(const CGirderKey& girderKey,Float64 Xgp) const override;
   Float64 ConvertPoiToGirderlineCoordinate(const pgsPointOfInterest& poi) const override;
   pgsPointOfInterest ConvertGirderlineCoordinateToPoi(GirderIndexType gdrIdx,Float64 Xgl) const override;
   Float64 ConvertRouteToBridgeLineCoordinate(Float64 station) const override;
   Float64 ConvertBridgeLineToRouteCoordinate(Float64 Xb) const override;
   Float64 ConvertPoiToBridgeLineCoordinate(const pgsPointOfInterest& poi) const override;

// ISectionProperties
public:
   const SectProp& GetSectionProperties(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::SectionPropertyType sectPropType) const override;

   pgsTypes::SectionPropertyMode GetSectionPropertiesMode() const override;

   pgsTypes::HaunchAnalysisSectionPropertiesType GetHaunchAnalysisSectionPropertiesType() const override;

   std::vector<WBFL::Geometry::Point2d> GetStressPoints(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig = nullptr) const override;
   void GetStressCoefficients(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig, Float64* pCa, Float64 *pCbx, Float64* pCby) const override;
   void GetStressCoefficients(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::SectionPropertyType spType, pgsTypes::StressLocation location, const GDRCONFIG* pConfig, Float64* pCa, Float64* pCbx, Float64* pCby) const override;
   void GetStressCoefficients(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::SectionPropertyType spType, pgsTypes::StressLocation location, const GDRCONFIG* pConfig, IndexType stressPointIdx, Float64* pCa, Float64* pCbx, Float64* pCby) const override;

   Float64 GetHg(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const override;
   Float64 GetAg(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   WBFL::Geometry::Point2d GetCentroid(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetIxx(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetIyy(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetIxy(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetXleft(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetXright(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetY(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetS(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetKt(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetKb(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetEIx(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const override;

   Float64 GetHg(pgsTypes::SectionPropertyType spType,IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const override;
   Float64 GetAg(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   WBFL::Geometry::Point2d GetCentroid(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetIxx(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetIyy(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetIxy(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetXleft(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetXright(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetY(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetS(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetKt(pgsTypes::SectionPropertyType spType,IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetKb(pgsTypes::SectionPropertyType spType,IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetEIx(pgsTypes::SectionPropertyType spType,IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const override;

   Float64 GetNetAg(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const override;
   Float64 GetNetIxx(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetNetIyy(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetNetIxy(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetNetYbg(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const override;
   Float64 GetNetYtg(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const override;
   Float64 GetNetAd(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const override;
   Float64 GetNetId(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const override;
   Float64 GetNetYbd(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const override;
   Float64 GetNetYtd(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi) const override;

   Float64 GetQSlab(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, const GDRCONFIG* pConfig = nullptr) const override;
   Float64 GetQ(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, Float64 Yclip) const override;
   Float64 GetQ(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, Float64 Yclip) const override;
   Float64 GetAcBottomHalf(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetAcTopHalf(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetEffectiveFlangeWidth(const pgsPointOfInterest& poi) const override;
   Float64 GetTributaryFlangeWidth(const pgsPointOfInterest& poi) const override;
   Float64 GetTributaryFlangeWidthEx(const pgsPointOfInterest& poi, Float64* pLftFw, Float64* pRgtFw) const override;
   Float64 GetEffectiveDeckArea(const pgsPointOfInterest& poi) const override;
   Float64 GetTributaryDeckArea(const pgsPointOfInterest& poi) const override;
   Float64 GetGrossDeckArea(const pgsPointOfInterest& poi) const override;
   Float64 GetStructuralHaunchDepth(const pgsPointOfInterest& poi,pgsTypes::HaunchAnalysisSectionPropertiesType haunchAType) const override;
   void ReportEffectiveFlangeWidth(const CGirderKey& girderKey,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const override;
   Float64 GetPerimeter(const pgsPointOfInterest& poi) const override;
   void GetSegmentVolumeAndSurfaceArea(const CSegmentKey& segmentKey, Float64* pVolume, Float64* pSurfaceArea, int surfaceAreaType = INCLUDE_HALF_INTERIOR_SURFACE_AREA) const override;
   void GetClosureJointVolumeAndSurfaceArea(const CClosureKey& closureKey, Float64* pVolume, Float64* pSurfaceArea) const override;
   void GetDeckVolumeAndSurfaceArea(Float64* pVolume, Float64* pSurfaceArea) const override;
   void GetBridgeStiffness(Float64 Xb, Float64* pEIxx, Float64* pEIyy, Float64* pEIxy) const override;
   Float64 GetBridgeEIxx(Float64 Xb) const override;
   Float64 GetBridgeEIyy(Float64 Xb) const override;
   Float64 GetBridgeEIxy(Float64 Xb) const override;
   Float64 GetSegmentWeightPerLength(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentWeight(const CSegmentKey& segmentKey) const override;
   Float64 GetSegmentHeightAtPier(const CSegmentKey& segmentKey,PierIndexType pierIdx) const override;
   Float64 GetSegmentHeightAtTemporarySupport(const CSegmentKey& segmentKey,SupportIndexType tsIdx) const override;
   Float64 GetSegmentHeight(const CPrecastSegmentData* pSegment, Float64 Xs) const override;
   bool IsStructuralSection(const pgsPointOfInterest& poi, IntervalIndexType intervalIdx) const override;

// IShapes
public:
   std::shared_ptr<WBFL::Geometry::Shape> GetSegmentShape(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,bool bOrient,pgsTypes::SectionCoordinateType coordinateType, IndexType* pGirderIndex=nullptr, IndexType* pSlabIndex=nullptr) const override;
   std::unique_ptr<WBFL::GenericBridge::GirderSection> CreateSegmentSection(const CPrecastSegmentData& segment, Float64 Xs, pgsTypes::SectionBias sectionBias) const override;
   std::unique_ptr<WBFL::Geometry::Shape> CreateSegmentShape(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::SectionCoordinateType coordinateType) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetSegmentSectionShape(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi, bool bOrient,pgsTypes::SectionCoordinateType csType, IndexType* pGirderIndex=nullptr, IndexType* pSlabIndex=nullptr) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetSlabShape(Float64 station,const std::optional<WBFL::COGO::Direction>& direction,bool bIncludeHaunchbool) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetSlabShapeWithoutHaunches(Float64 station,const std::optional<WBFL::COGO::Direction>& direction) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetHaunchShape(const CSegmentKey& segmentKey,Float64 Xs,MatingSurfaceIndexType msIdx) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetLeftTrafficBarrierShape(Float64 station,const std::optional<WBFL::COGO::Direction>& direction) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetRightTrafficBarrierShape(Float64 station,const std::optional<WBFL::COGO::Direction>& direction) const override;
   std::pair<std::shared_ptr<WBFL::Geometry::Shape>,std::shared_ptr<WBFL::Geometry::Shape>> GetJointShapes(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, bool bOrient, pgsTypes::SectionCoordinateType coordinateType) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetSlabAnalysisShape(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,Float64 haunchDepth, bool bFollowMatingSurfaceProfile) const override;

// IBarriers
public:
   Float64 GetAtb(pgsTypes::TrafficBarrierOrientation orientation) const override;
   Float64 GetItb(pgsTypes::TrafficBarrierOrientation orientation) const override;
   Float64 GetYbtb(pgsTypes::TrafficBarrierOrientation orientation) const override;
   Float64 GetInterfaceWidth(pgsTypes::TrafficBarrierOrientation orientation) const override;
   Float64 GetExteriorBarrierWeight(pgsTypes::TrafficBarrierOrientation orientation) const override;
   Float64 GetExteriorBarrierCgToDeckEdge(pgsTypes::TrafficBarrierOrientation orientation) const override;
   bool HasInteriorBarrier(pgsTypes::TrafficBarrierOrientation orientation) const override;
   Float64 GetInteriorBarrierWeight(pgsTypes::TrafficBarrierOrientation orientation) const override;
   Float64 GetInteriorBarrierCgToDeckEdge(pgsTypes::TrafficBarrierOrientation orientation) const override;
   pgsTypes::TrafficBarrierOrientation GetNearestBarrier(const CSegmentKey& segmentKey) const override;
   Float64 GetSidewalkWeight(pgsTypes::TrafficBarrierOrientation orientation) const override;
   void GetSidewalkDeadLoadEdges(pgsTypes::TrafficBarrierOrientation orientation, Float64* pintEdge, Float64* pextEdge) const override;
   void GetSidewalkPedLoadEdges(pgsTypes::TrafficBarrierOrientation orientation, Float64* pintEdge, Float64* pextEdge) const override;
   bool HasSidewalk(pgsTypes::TrafficBarrierOrientation orientation) const override;

// ISegmentLiftingPointsOfInterest
public:
   void GetLiftingPointsOfInterest(const CSegmentKey& segmentKey,PoiAttributeType attrib, PoiList* pPoiList,Uint32 mode = POIFIND_OR) const override;
   void GetLiftingDesignPointsOfInterest(const CSegmentKey& segmentKey,Float64 overhang,PoiAttributeType attrib, std::vector<pgsPointOfInterest>* pvPoi,Uint32 mode = POIFIND_OR) const override;

// ISegmentHaulingPointsOfInterest
public:
   void GetHaulingPointsOfInterest(const CSegmentKey& segmentKey,PoiAttributeType attrib,PoiList* pPoiList,Uint32 mode = POIFIND_OR) const override;
   void GetHaulingDesignPointsOfInterest(const CSegmentKey& segmentKey,Uint16 nPnts,Float64 leftOverhang,Float64 rightOverhang,PoiAttributeType attrib, std::vector<pgsPointOfInterest> * pvPoi,Uint32 mode = POIFIND_OR) const override;
   Float64 GetMinimumOverhang(const CSegmentKey& segmentKey) const override;

// IBridgeDescriptionEventSink
public:
   HRESULT OnBridgeChanged(CBridgeChangedHint* pHint) override;
   HRESULT OnGirderFamilyChanged() override;
   HRESULT OnGirderChanged(const CGirderKey& girderKey,Uint32 lHint) override;
   HRESULT OnLiveLoadChanged() override;
   HRESULT OnLiveLoadNameChanged(LPCTSTR strOldName,LPCTSTR strNewName) override;
   HRESULT OnConstructionLoadChanged() override;

// ISpecificationEventSink
public:
   HRESULT OnSpecificationChanged() override;
   HRESULT OnAnalysisTypeChanged() override;

// ILossParametersEventSink
public:
   HRESULT OnLossParametersChanged() override;

// IUserDefinedLoads
public:
   bool DoUserLoadsExist(const CSpanKey& spanKey) const override;
   bool DoUserLoadsExist(const CGirderKey& girderKey) const override;
   bool DoUserLoadsExist(const CSpanKey& spanKey,IUserDefinedLoads::UserDefinedLoadCase loadCase) const override;
   bool DoUserLoadsExist(const CGirderKey& girderKey,IUserDefinedLoads::UserDefinedLoadCase loadCase) const override;
   bool DoUserLoadsExist(const CSpanKey& spanKey,IntervalIndexType intervalIdx) const override;
   bool DoUserLoadsExist(const CGirderKey& girderKey,IntervalIndexType intervalIdx) const override;
   bool DoUserLoadsExist(const CSpanKey& spanKey,IntervalIndexType intervalIdx,IUserDefinedLoads::UserDefinedLoadCase loadCase) const override;
   bool DoUserLoadsExist(const CGirderKey& girderKey,IntervalIndexType intervalIdx,IUserDefinedLoads::UserDefinedLoadCase loadCase) const override;
   bool DoUserLoadsExist(const CSpanKey& spanKey,IntervalIndexType firstIntervalIdx,IntervalIndexType lastIntervalIdx) const override;
   bool DoUserLoadsExist(const CGirderKey& girderKey,IntervalIndexType firstIntervalIdx,IntervalIndexType lastIntervalIdx) const override;
   bool DoUserLoadsExist(const CSpanKey& spanKey,IntervalIndexType firstIntervalIdx,IntervalIndexType lastIntervalIdx,IUserDefinedLoads::UserDefinedLoadCase loadCase) const override;
   bool DoUserLoadsExist(const CGirderKey& girderKey,IntervalIndexType firstIntervalIdx,IntervalIndexType lastIntervalIdx,IUserDefinedLoads::UserDefinedLoadCase loadCase) const override;
   const std::vector<UserPointLoad>* GetPointLoads(IntervalIndexType intervalIdx,const CSpanKey& spanKey) const override;
   const std::vector<UserDistributedLoad>* GetDistributedLoads(IntervalIndexType intervalIdx,const CSpanKey& spanKey) const override;
   const std::vector<UserMomentLoad>* GetMomentLoads(IntervalIndexType intervalIdx,const CSpanKey& spanKey) const override;
   const std::vector<IntervalIndexType> GetUserDefinedLoadIntervals(const CGirderKey& girderKey) const override;

// ITempSupport
public:
   PierPoints GetControlPoints(SupportIndexType tsIdx,pgsTypes::PlanCoordinateType pcType) const override;
   WBFL::COGO::Direction GetDirection(SupportIndexType tsIdx) const override;
   WBFL::COGO::Angle GetSkew(SupportIndexType tsIdx) const override;
   std::vector<SupportIndexType> GetTemporarySupports(GroupIndexType grpIdx) const override;
   std::vector<TEMPORARYSUPPORTELEVATIONDETAILS> GetElevationDetails(SupportIndexType tsIdx,GirderIndexType gdrIndex) const override;

// IGirder
public:
   bool    IsPrismatic(IntervalIndexType intervalIdx,const CSegmentKey& segmentKey) const override;
   bool    IsSymmetricSegment(const CSegmentKey& segmentKey) const override;
   bool    IsSymmetric(IntervalIndexType intervalIdx,const CGirderKey& girderKey) const override; 
   std::shared_ptr<const WBFL::GenericBridge::GirderSection> GetGirderSection(const pgsPointOfInterest& poi) const override;
   MatingSurfaceIndexType  GetMatingSurfaceCount(const CGirderKey& girderKey) const override;
   Float64 GetMatingSurfaceLocation(const pgsPointOfInterest& poi,MatingSurfaceIndexType msIdx, bool bGirderOnly = false) const override;
   Float64 GetMatingSurfaceWidth(const pgsPointOfInterest& poi,MatingSurfaceIndexType msIdx, bool bGirderOnly = false) const override;
   std::optional<std::vector<WBFL::Geometry::Point2d>> GetMatingSurfaceProfile(const pgsPointOfInterest& poi, MatingSurfaceIndexType msIdx, bool bGirderOnly) const override;
   FlangeIndexType GetTopFlangeCount(const CGirderKey& girderKey) const override;
   Float64 GetTopFlangeLocation(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const override;
   Float64 GetTopFlangeWidth(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const override;
   Float64 GetTopFlangeThickness(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const override;
   Float64 GetTopFlangeSpacing(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const override;
   bool CanTopFlangeBeLongitudinallyThickened(const CSegmentKey& segmentKey) const override;
   pgsTypes::TopFlangeThickeningType GetTopFlangeThickeningType(const CSegmentKey& segmentKey) const override;
   Float64 GetTopFlangeThickening(const CSegmentKey& segmentKey) const override;
   Float64 GetTopFlangeThickening(const pgsPointOfInterest& poi) const override;
   Float64 GetTopFlangeThickening(const CSegmentKey& segmentKey, Float64 Xpoi) const override;
   Float64 GetTopFlangeThickening(const CPrecastSegmentData* pSegment, Float64 Xs) const override;
   bool CanWebBeThickened(const CSegmentKey& segmentKey) const override;
   Float64 GetWebThickening(const pgsPointOfInterest& poi) const override;
   Float64 GetWebThickening(const CSegmentKey& segmentKey, Float64 Xpoi, pgsTypes::SectionBias sectionBias) const override;
   Float64 GetTopFlangeWidth(const pgsPointOfInterest& poi) const override;
   Float64 GetTopWidth(const pgsPointOfInterest& poi, Float64* pLeft=nullptr, Float64* pRight=nullptr) const override;
   FlangeIndexType GetBottomFlangeCount(const CGirderKey& girderKey) const override;
   Float64 GetBottomFlangeLocation(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const override;
   Float64 GetBottomFlangeWidth(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const override;
   Float64 GetBottomFlangeThickness(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const override;
   Float64 GetBottomFlangeSpacing(const pgsPointOfInterest& poi,FlangeIndexType flangeIdx) const override;
   Float64 GetBottomFlangeWidth(const pgsPointOfInterest& poi) const override;
   Float64 GetBottomWidth(const pgsPointOfInterest& poi, Float64* pLeft=nullptr, Float64* pRight=nullptr) const override;
   Float64 GetMinWebWidth(const pgsPointOfInterest& poi) const override;
   Float64 GetWebThicknessAtDuct(const pgsPointOfInterest& poi,DuctIndexType ductIdx) const override;
   Float64 GetMinTopFlangeThickness(const pgsPointOfInterest& poi) const override;
   Float64 GetMinBottomFlangeThickness(const pgsPointOfInterest& poi) const override;
   Float64 GetHeight(const pgsPointOfInterest& poi) const override;
   Float64 GetShearWidth(const pgsPointOfInterest& poi) const override;
   Float64 GetShearInterfaceWidth(const pgsPointOfInterest& poi) const override;
   InterfaceShearWidthDetails GetInterfaceShearWidthDetails(const pgsPointOfInterest& poi) const override;
   WebIndexType GetWebCount(const CGirderKey& girderKey) const override;
   Float64 GetWebLocation(const pgsPointOfInterest& poi,WebIndexType webIdx) const override;
   Float64 GetWebSpacing(const pgsPointOfInterest& poi,WebIndexType spaceIdx) const override;
   Float64 GetWebThickness(const pgsPointOfInterest& poi,WebIndexType webIdx) const override;
   Float64 GetCL2ExteriorWebDistance(const pgsPointOfInterest& poi) const override;
   Float64 GetWebWidth(const pgsPointOfInterest& poi) const override;
   SegmentEndPoints GetSegmentEndPoints(const CSegmentKey& segmentKey,pgsTypes::PlanCoordinateType pcType) const override;
   SegmentPlanPoints GetSegmentPlanPoints(const CSegmentKey& segmentKey, pgsTypes::PlanCoordinateType pcType) const override;
   Float64 GetOrientation(const CSegmentKey& segmentKey) const override;
   Float64 GetWorkPointShiftOffset(const CSegmentKey& segmentKey) const override;
   Float64 GetTransverseTopFlangeSlope(const CSegmentKey& segmentKey) const override;
   Float64 GetProfileChordElevation(const pgsPointOfInterest& poi) const override;
   Float64 GetTopGirderChordElevation(const pgsPointOfInterest& poi) const override;
   Float64 GetTopGirderChordElevation(const pgsPointOfInterest& poi, Float64 Astart, Float64 Aend) const override;
   Float64 GetSplittingZoneHeight(const pgsPointOfInterest& poi) const override;
   pgsTypes::SplittingDirection GetSplittingDirection(const CGirderKey& girderKey) const override;
   bool CanPrecamber(const CSegmentKey& segmentKey) const override;
   Float64 GetPrecamber(const CSegmentKey& segmentKey) const override;
   Float64 GetPrecamber(const pgsPointOfInterest& poi) const override;
   Float64 GetPrecamber(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const override;
   Float64 GetPrecamber(const CPrecastSegmentData* pSegment, Float64 Xs) const override;
   Float64 GetPrecamberSlope(const pgsPointOfInterest& poi) const override;
   bool HasShearKey(const CGirderKey& girderKey,pgsTypes::SupportedBeamSpacing spacingType) const override;
   void GetShearKeyAreas(const CGirderKey& girderKey,pgsTypes::SupportedBeamSpacing spacingType,Float64* uniformArea, Float64* areaPerJoint) const override;
   bool HasStructuralLongitudinalJoints() const override;
   Float64 GetStructuralLongitudinalJointWidth(const pgsPointOfInterest& poi) const override;
   void GetStructuralLongitudinalJointWidth(const pgsPointOfInterest& poi, Float64* pLeft, Float64* pRight) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetSegmentPlan(const CSegmentKey& segmentKey) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetSegmentProfile(const CSegmentKey& segmentKey,bool bIncludeClosure) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetSegmentProfile(const CSegmentKey& segmentKey,const CSplicedGirderData* pGirder,bool bIncludeClosure) const override;
   std::shared_ptr<WBFL::Geometry::Shape> GetClosureJointProfile(const CClosureKey& closureKey) const override;
   Float64 GetSegmentHeight(const CSegmentKey& segmentKey,const CSplicedGirderData* pSplicedGirder,Float64 Xsp) const override;
   std::vector<WBFL::Geometry::Point2d> GetSegmentBottomFlangeProfile(const CSegmentKey& segmentKey,bool bIncludeClosure) const override;
   std::vector<WBFL::Geometry::Point2d> GetSegmentBottomFlangeProfile(const CSegmentKey& segmentKey,const CSplicedGirderData* pGirder,bool bIncludeClosure) const override;
   WBFL::COGO::Direction GetSegmentDirection(const CSegmentKey& segmentKey) const override;
   void GetSegmentEndDistance(const CSegmentKey& segmentKey,Float64* pStartEndDistance,Float64* pEndEndDistance) const override;
   void GetSegmentEndDistance(const CSegmentKey& segmentKey,const CSplicedGirderData* pGirder,Float64* pStartEndDistance,Float64* pEndEndDistance) const override;
   void GetSegmentBearingOffset(const CSegmentKey& segmentKey,Float64* pStartBearingOffset,Float64* pEndBearingOffset) const override;
   void GetSegmentStorageSupportLocations(const CSegmentKey& segmentKey,Float64* pDistFromLeftEnd,Float64* pDistFromRightEnd) const override;
   void GetSegmentReleaseSupportLocations(const CSegmentKey& segmentKey,Float64* pDistFromLeftEnd,Float64* pDistFromRightEnd) const override;
   const WBFL::Stability::Girder* GetSegmentLiftingStabilityModel(const CSegmentKey& segmentKey) const override;
   const WBFL::Stability::LiftingStabilityProblem* GetSegmentLiftingStabilityProblem(const CSegmentKey& segmentKey) const override;
   const WBFL::Stability::LiftingStabilityProblem* GetSegmentLiftingStabilityProblem(const CSegmentKey& segmentKey,const HANDLINGCONFIG& handlingConfig,std::shared_ptr<ISegmentLiftingDesignPointsOfInterest> pPoiD) const override;
   const WBFL::Stability::Girder* GetSegmentHaulingStabilityModel(const CSegmentKey& segmentKey) const override;
   const WBFL::Stability::HaulingStabilityProblem* GetSegmentHaulingStabilityProblem(const CSegmentKey& segmentKey) const override;
   const WBFL::Stability::HaulingStabilityProblem* GetSegmentHaulingStabilityProblem(const CSegmentKey& segmentKey,const HANDLINGCONFIG& handlingConfig,std::shared_ptr<ISegmentHaulingDesignPointsOfInterest> pPOId) const override;
   std::vector<std::tuple<Float64, Float64, std::_tstring>> GetWebSections(const pgsPointOfInterest& poi) const override;

// IGirderTendonGeometry
public:
   DuctIndexType GetDuctCount(const CGirderKey& girderKey) const override;
   void GetDuctRange(const CGirderKey& girderKey, DuctIndexType ductIdx, Float64* pXgs, Float64* pXge) const override;
   bool IsOnDuct(const pgsPointOfInterest& poi, DuctIndexType ductIdx) const override;
   std::vector<WBFL::Geometry::Point2d> GetDuctCenterline(const CGirderKey& girderKey,DuctIndexType ductIdx) const override;
   std::vector<WBFL::Geometry::Point3d> GetDuctCenterline3d(const CGirderKey& girderKey,DuctIndexType ductIdx) const override;
   std::vector<WBFL::Geometry::Point2d> GetDuctCenterline(const CGirderKey& girderKey, const CSplicedGirderData* pGirder, DuctIndexType ductIdx, const CPTData* pPTData) const override;
   std::vector<WBFL::Geometry::Point2d> GetDuctCenterline(const CGirderKey& girderKey, const CSplicedGirderData* pGirder, const CDuctData* pDuctData) const override;
   std::optional<WBFL::Geometry::Point2d> GetGirderDuctPoint(const pgsPointOfInterest& poit,DuctIndexType ductIdx) const override;
   std::optional<WBFL::Geometry::Point2d> GetGirderDuctPoint(const CGirderKey& girderKey,Float64 Xg,DuctIndexType ductIdx) const override;
   Float64 GetOutsideDiameter(const CGirderKey& girderKey,DuctIndexType ductIdx) const override;
   Float64 GetInsideDiameter(const CGirderKey& girderKey,DuctIndexType ductIdx) const override;
   Float64 GetNominalDiameter(const CGirderKey& girderKey, DuctIndexType ductIdx) const override;
   Float64 GetInsideDuctArea(const CGirderKey& girderKey,DuctIndexType ductIdx) const override;
   StrandIndexType GetTendonStrandCount(const CGirderKey& girderKey,DuctIndexType ductIdx) const override;
   Float64 GetGirderTendonArea(const CGirderKey& girderKey,IntervalIndexType intervalIdx,DuctIndexType ductIdx) const override;
   WBFL::Geometry::Vector3d GetGirderTendonSlope(const pgsPointOfInterest& poi,DuctIndexType ductIdx) const override;
   WBFL::Geometry::Vector3d GetGirderTendonSlope(const CGirderKey& girderKey,Float64 Xg,DuctIndexType ductIdx) const override;
   Float64 GetMinimumRadiusOfCurvature(const CGirderKey& girderKey,DuctIndexType ductIdx) const override;
   Float64 GetPjack(const CGirderKey& girderKey,DuctIndexType ductIdx) const override;
   Float64 GetFpj(const CGirderKey& girderKey,DuctIndexType ductIdx) const override;
   Float64 GetGirderDuctOffset(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,DuctIndexType ductIdx) const override;
   Float64 GetDuctLength(const CGirderKey& girderKey,DuctIndexType ductIdx) const override;
   WBFL::Geometry::Point2d GetGirderTendonEccentricity(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,DuctIndexType ductIdx) const override;
   WBFL::Geometry::Point2d GetGirderTendonEccentricity(pgsTypes::SectionPropertyType spType,IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,DuctIndexType ductIdx) const override;
   Float64 GetGirderTendonAngularChange(const pgsPointOfInterest& poi,DuctIndexType ductIdx,pgsTypes::MemberEndType endType) const override;
   Float64 GetGirderTendonAngularChange(const pgsPointOfInterest& poi1,const pgsPointOfInterest& poi2,DuctIndexType ductIdx) const override;
   pgsTypes::JackingEndType GetJackingEnd(const CGirderKey& girderKey,DuctIndexType ductIdx) const override;
   Float64 GetGirderAptTopHalf(const pgsPointOfInterest& poi) const override;
   Float64 GetGirderAptBottomHalf(const pgsPointOfInterest& poi) const override;


// ISegmentTendonGeometry
public:
   DuctIndexType GetDuctCount(const CSegmentKey& segmentKey) const override;
   DuctIndexType GetMaxDuctCount(const CGirderKey& girderKey) const override;
   bool IsOnDuct(const pgsPointOfInterest& poi) const override;
   std::vector<WBFL::Geometry::Point2d> GetDuctCenterline(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const override;
   std::vector<WBFL::Geometry::Point3d> GetDuctCenterline3d(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const override;
   std::vector<WBFL::Geometry::Point2d> GetDuctCenterline(const CSegmentKey& segmentKey, const CPrecastSegmentData* pSegment, DuctIndexType ductIdx, const CSegmentPTData* pPTData) const override;
   std::vector<WBFL::Geometry::Point2d> GetDuctCenterline(const CSegmentKey& segmentKey, const CPrecastSegmentData* pSegment, const CSegmentDuctData* pDuctData) const override;
   std::optional<WBFL::Geometry::Point2d> GetSegmentDuctPoint(const CSegmentKey& segmentKey, Float64 Xs, DuctIndexType ductIdx) const override;
   std::optional<WBFL::Geometry::Point2d> GetSegmentDuctPoint(const pgsPointOfInterest& poi, DuctIndexType ductIdx) const override;
   WBFL::Geometry::Point3d GetSegmentDuctPoint3d(const pgsPointOfInterest& poi, const CPrecastSegmentData* pSegment, DuctIndexType ductIdx) const override;
   WBFL::Geometry::Point3d GetSegmentDuctPoint3d(const pgsPointOfInterest& poi, const CPrecastSegmentData* pSegment, const CSegmentDuctData* pDuctData) const override;
   Float64 GetOutsideDiameter(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const override;
   Float64 GetInsideDiameter(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const override;
   Float64 GetNominalDiameter(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const override;
   Float64 GetInsideDuctArea(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const override;
   StrandIndexType GetTendonStrandCount(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const override;
   Float64 GetSegmentTendonArea(const CSegmentKey& segmentKey, IntervalIndexType intervalIdx, DuctIndexType ductIdx) const override;
   WBFL::Geometry::Vector3d GetSegmentTendonSlope(const pgsPointOfInterest& poi, DuctIndexType ductIdx) const override;
   WBFL::Geometry::Vector3d GetSegmentTendonSlope(const CSegmentKey& segmentKey, Float64 Xs, DuctIndexType ductIdx) const override;
   Float64 GetMinimumRadiusOfCurvature(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const override;
   Float64 GetPjack(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const override;
   Float64 GetFpj(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const override;
   Float64 GetSegmentDuctOffset(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, DuctIndexType ductIdx) const override;
   Float64 GetDuctLength(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const override;
   WBFL::Geometry::Point2d GetSegmentTendonEccentricity(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, DuctIndexType ductIdx) const override;
   WBFL::Geometry::Point2d GetSegmentTendonEccentricity(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, DuctIndexType ductIdx) const override;
   Float64 GetSegmentTendonAngularChange(const pgsPointOfInterest& poi, DuctIndexType ductIdx, pgsTypes::MemberEndType endType) const override;
   Float64 GetSegmentTendonAngularChange(const pgsPointOfInterest& poi1, const pgsPointOfInterest& poi2, DuctIndexType ductIdx) const override;
   pgsTypes::JackingEndType GetJackingEnd(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const override;
   Float64 GetSegmentAptTopHalf(const pgsPointOfInterest& poi) const override;
   Float64 GetSegmentAptBottomHalf(const pgsPointOfInterest& poi) const override;

// IIntervals
public:
   IntervalIndexType GetIntervalCount() const override;
   EventIndexType GetStartEvent(IntervalIndexType idx) const override; 
   EventIndexType GetEndEvent(IntervalIndexType idx) const override; 
   Float64 GetTime(IntervalIndexType idx,pgsTypes::IntervalTimeType timeType) const override;
   Float64 GetDuration(IntervalIndexType idx) const override;
   std::_tstring GetDescription(IntervalIndexType idx) const override;
   IntervalIndexType GetInterval(EventIndexType eventIdx) const override;
   IntervalIndexType GetErectPierInterval(PierIndexType pierIdx) const override;
   IntervalIndexType GetFirstStressStrandInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetLastStressStrandInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetStressStrandInterval(const CSegmentKey& segmentKey) const override;
   IntervalIndexType GetFirstPrestressReleaseInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetLastPrestressReleaseInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetPrestressReleaseInterval(const CSegmentKey& segmentKey) const override;
   IntervalIndexType GetLiftSegmentInterval(const CSegmentKey& segmentKey) const override;
   IntervalIndexType GetFirstLiftSegmentInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetLastLiftSegmentInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetStorageInterval(const CSegmentKey& segmentKey) const override;
   IntervalIndexType GetFirstStorageInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetLastStorageInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetHaulSegmentInterval(const CSegmentKey& segmentKey) const override;
   bool IsHaulSegmentInterval(IntervalIndexType intervalIdx) const override;
   IntervalIndexType GetFirstSegmentErectionInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetLastSegmentErectionInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetErectSegmentInterval(const CSegmentKey& segmentKey) const override;
   bool IsSegmentErectionInterval(IntervalIndexType intervalIdx) const override;
   bool IsSegmentErectionInterval(const CGirderKey& girderKey,IntervalIndexType intervalIdx) const override;
   IntervalIndexType GetTemporaryStrandStressingInterval(const CSegmentKey& segmentKey) const override;
   IntervalIndexType GetTemporaryStrandInstallationInterval(const CSegmentKey& segmentKey) const override;
   IntervalIndexType GetTemporaryStrandRemovalInterval(const CSegmentKey& segmentKey) const override;
   IntervalIndexType GetCastClosureJointInterval(const CClosureKey& closureKey) const override;
   IntervalIndexType GetCompositeClosureJointInterval(const CClosureKey& closureKey) const override;
   IntervalIndexType GetFirstCompositeClosureJointInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetLastCompositeClosureJointInterval(const CGirderKey& girderKey) const override;
   void GetContinuityInterval(PierIndexType pierIdx,IntervalIndexType* pBack,IntervalIndexType* pAhead) const override;
   IntervalIndexType GetCastIntermediateDiaphragmsInterval() const override;
   IntervalIndexType GetCompositeIntermediateDiaphragmsInterval() const override;
   IntervalIndexType GetCastLongitudinalJointInterval() const override;
   IntervalIndexType GetCompositeLongitudinalJointInterval() const override;
   IntervalIndexType GetCastDeckInterval(IndexType castingRegionIdx) const override;
   IntervalIndexType GetFirstCastDeckInterval() const override;
   IntervalIndexType GetLastCastDeckInterval() const override;
   IntervalIndexType GetCompositeDeckInterval(IndexType castingRegionIdx) const override;
   IntervalIndexType GetFirstCompositeDeckInterval() const override;
   IntervalIndexType GetLastCompositeDeckInterval() const override;
   IntervalIndexType GetCastShearKeyInterval() const override;
   IntervalIndexType GetConstructionLoadInterval() const override;
   IntervalIndexType GetLiveLoadInterval() const override;
   IntervalIndexType GetLoadRatingInterval() const override;
   IntervalIndexType GetOverlayInterval() const override;
   IntervalIndexType GetInstallRailingSystemInterval() const override;
   IntervalIndexType GetStressSegmentTendonInterval(const CSegmentKey& segmentKey) const override;
   IntervalIndexType GetFirstSegmentTendonStressingInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetLastSegmentTendonStressingInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetFirstGirderTendonStressingInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetLastGirderTendonStressingInterval(const CGirderKey& girderKey) const override;
   IntervalIndexType GetStressGirderTendonInterval(const CGirderKey& girderKey,DuctIndexType ductIdx) const override;
   bool IsGirderTendonStressingInterval(const CGirderKey& girderKey,IntervalIndexType intervalIdx) const override;
   bool IsSegmentTendonStressingInterval(const CSegmentKey& segmentKey, IntervalIndexType intervalIdx) const override;
   bool IsStressingInterval(const CGirderKey& girderKey,IntervalIndexType intervalIdx) const override;
   IntervalIndexType GetTemporarySupportErectionInterval(SupportIndexType tsIdx) const override;
   IntervalIndexType GetTemporarySupportRemovalInterval(SupportIndexType tsIdx) const override;
   std::vector<IntervalIndexType> GetTemporarySupportRemovalIntervals(GroupIndexType groupIdx) const override;
   std::vector<IntervalIndexType> GetUserDefinedLoadIntervals(const CSpanKey& spanKey) const override;
   std::vector<IntervalIndexType> GetUserDefinedLoadIntervals(const CSpanKey& spanKey,pgsTypes::ProductForceType pfType) const override;
   bool IsUserDefinedLoadingInterval(IntervalIndexType intervalIdx) const override;
   IntervalIndexType GetNoncompositeUserLoadInterval() const override;
   IntervalIndexType GetCompositeUserLoadInterval() const override;
   IntervalIndexType GetLastNoncompositeInterval() const override;
   IntervalIndexType GetLastCompositeInterval() const override;
   IntervalIndexType GetGeometryControlInterval() const override;
   std::vector<IntervalIndexType> GetReportingGeometryControlIntervals() const override;
   std::vector<IntervalIndexType> GetSpecCheckGeometryControlIntervals() const override;


private:
   EAF_DECLARE_AGENT_DATA;

   Uint16 m_Level;
   IDType m_dwBridgeDescCookie;
   IDType m_dwSpecificationCookie;
   IDType m_dwLossParametersCookie;

   StatusGroupIDType m_LoadStatusGroupID; // ID used to identify user load-related status items created by this agent
   StatusGroupIDType m_HandlingParametersGroupID; // ID used to identify handling parameter related status items created by this agent

   std::shared_ptr<WBFL::COGO::Model> m_CogoModel; // the roadway
   std::shared_ptr<WBFL::GenericBridge::Bridge> m_pBridgeModel;
   std::shared_ptr<CFlangeWidthCalculator> m_pFlangeWidthCalculator;
   std::unique_ptr<CGirderSectionCalculator> m_pSectionCalculator;
   CBridgeStrands m_Strands;
   std::shared_ptr<WBFL::COGO::BridgeFramingGeometry> m_BridgeGeometry; // the framing plan

   // Add these values to local coordinates to get global coordinates
   Float64 m_DeltaX;
   Float64 m_DeltaY;


   std::map<IndexType,std::pair<IndexType,IDType>> m_CompoundCurveKeys; // key is hc index in cogo model. value is (input hc index,cogomodel curve id)... if an input curve has zero radius it is not created in the curve collection in the cogo model
   std::map<IndexType,std::pair<IndexType,IDType>> m_VertCurveKeys;

   // gets a horizontal curve in local coordinates without making a copy
   std::shared_ptr<const WBFL::COGO::CompoundCurve> GetCurve(IndexType idx) const;

   // Cache state of asymmetric prestressing information
   enum AsymmetricPrestressing  { Unknown, Yes,  No  };
   mutable AsymmetricPrestressing m_AsymmetricPrestressing{ Unknown };

   // Cache of IsBiaxialBendingIgnored. It is called for every stress and eccentricity, and reading the registry each time is costly
   mutable AsymmetricPrestressing m_BiaxialBendingIgnored{ Unknown };

   // Cache of HasAsymmetricGirders, for the same reason
   mutable AsymmetricPrestressing m_AsymmetricGirders{ Unknown };
   bool DetermineAsymmetricGirders() const;

   // Gets the debonding of one strand type, sorted by strand index
   // They are cached until the bridge model is invalidated, because they are needed for every strand
   const DebondConfigCollection& GetDebondConfiguration(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType) const;
   mutable std::map<std::pair<CSegmentKey, pgsTypes::StrandType>, DebondConfigCollection> m_DebondConfigurations;
   static DebondConfigCollection GetDebondConfiguration(const CStrandData& strands, pgsTypes::StrandType strandType, const ConfigStrandFillTool& fillTool);

   // Returns true if biaxial bending is ignored, by the girder section (IAsymmetricSection::IgnoreBiaxialBending) or the IgnoreBiaxialBending registry setting
   bool IsBiaxialBendingIgnored() const;

   // Returns true if strand ecc.X() and the stress points at the corners of the girder are used.
   // This is the case when the girders have an asymmetric section or asymmetric prestressing.
   bool HasBiaxialBending() const;

   // Returns the girder stress points for biaxial bending, in Centroidal coordinates. Sections that implement IAsymmetricSection
   // provide the stress points. Other sections are taken to be symmetric, and the stress points are the left and right corners
   // at the top or bottom of the girder, half of the top or bottom width from the centroid.
   std::vector<WBFL::Geometry::Point2d> GetBiaxialStressPoints(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StressLocation location, const GDRCONFIG* pConfig, const WBFL::Geometry::ShapeProperties& shapeProps, const WBFL::GenericBridge::GirderSection* pGirder) const;

   // Returns the X coordinate of the origin of Girder Section coordinates in Centroidal coordinates. Add it to an X coordinate in
   // Girder Section coordinates to get the Centroidal coordinate. The centroid is for the section in this interval, which can be composite.
   Float64 GetGirderSectionOriginOffset(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const;

   // Computes the stress coefficients. If stressPointIdx is INVALID_INDEX, the coefficients are for the controlling stress point,
   // otherwise they are for the stress point with index stressPointIdx in the container returned by GetStressPoints.
   void GetStressCoefficients_Private(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::SectionPropertyType spType, pgsTypes::StressLocation location, const GDRCONFIG* pConfig, IndexType stressPointIdx, Float64* pCa, Float64* pCbx, Float64* pCby) const;

   CConcreteManager m_ConcreteManager;
   CIntervalManager m_IntervalManager;

   struct PoiLocation
   {
      PoiIDType ID;
      Float64 Station;
      Float64 Offset;
      WBFL::Geometry::Point2d pntLocal;
      WBFL::Geometry::Point2d pntGlobal;

      bool operator<(const PoiLocation& other) const { return ID < other.ID; }
   };
   typedef std::set<PoiLocation> PoiLocationCache;
   mutable std::unique_ptr<PoiLocationCache> m_pPoiLocationCache;
   std::pair<WBFL::Geometry::Point2d,WBFL::Geometry::Point2d> GetPoiLocation(const pgsPointOfInterest& poi, Float64* pStation, Float64* pOffset) const;
   void InvalidatePoiLocationCache();

   // containers to cache shapes cut at various stations
   struct SectionCutKey
   {
      Float64 station;
      Float64 direction;
      bool operator<(const SectionCutKey& other) const
      {
         if ( station < other.station )
         {
            return true;
         }

         // use ==, not IsEqual()
         // IsEqual() makes this an invalid predicate for
         // the sort of the map
         if ( station == other.station )
         {
            if ( direction < other.direction )
            {
               return true;
            }
         }

         return false;
      }
   };
   using ShapeContainer = std::map<SectionCutKey, std::shared_ptr<const WBFL::Geometry::Shape>>;
   mutable ShapeContainer m_DeckShapes; // cache
   mutable ShapeContainer m_LeftBarrierShapes;
   mutable ShapeContainer m_RightBarrierShapes;

   // for ISectionProperties
   // Section Properties

   typedef std::map<PoiIntervalKey,SectProp> SectPropContainer; // Key = PoiIntervalKey object
   std::array<std::unique_ptr<SectPropContainer>, pgsTypes::sptSectionPropertyTypeCount> m_pSectProps; // index = one of the pgsTypes::SectionPropertyType constants

   // These are the last on the fly section property results
   // (LOTF = last on the fly)
   mutable PoiIntervalKey m_LOTFSectionPropertiesKey;
   mutable pgsTypes::SectionPropertyType m_LOTFSectionPropertiesType;
   mutable SectProp m_LOTFSectionProperties;

   void InvalidateSectionProperties(pgsTypes::SectionPropertyType sectPropType);
   pgsTypes::SectionPropertyType GetSectionPropertiesType() const; // returns the section properties types for the current section properties mode
   PoiIntervalKey GetSectionPropertiesKey(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,pgsTypes::SectionPropertyType sectPropType) const;

   CGirderSectionCalculator::Cut GetCut(const pgsPointOfInterest& poi) const;
   WBFL::GenericBridgeTools::HaunchMethod GetHaunchMethod() const;
   std::shared_ptr<WBFL::Geometry::Shape> CreateGirderShape(const SectProp& props) const;
   Float64 ComputeY(IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,pgsTypes::StressLocation location,const WBFL::Geometry::ShapeProperties& sprops) const;

   // Points of interest for precast segments (precast girders/spliced girder segments)
   std::unique_ptr<pgsPoiMgr> m_pPoiMgr;
   pgsPoiMgr* CreatePoiManager();
   void InvalidatePointsOfInterest();
   std::set<CGirderKey> m_ValidatedPoi;

   // keeps track of which girders have had critical sections locations determined
   mutable std::array<std::set<CGirderKey>,9> m_CriticalSectionState; // use the LimitStateToShearIndex method to map limit state to array index

   class CUserLoadKey : public CSpanKey
   {
   public:
      CUserLoadKey(const CSpanKey& key,IntervalIndexType intervalIdx) :
         CSpanKey(key.spanIndex,key.girderIndex),m_IntervalIdx(intervalIdx) {}
      
         CUserLoadKey(const CUserLoadKey& rOther) :
         CSpanKey(rOther),m_IntervalIdx(rOther.m_IntervalIdx){}

      bool operator<(const CUserLoadKey& rOther) const
      {
         if ( CSpanKey::operator<(rOther) || 
            ( CSpanKey::IsEqual(rOther) && m_IntervalIdx < rOther.m_IntervalIdx) )
         {
            return true;
         }

         return false;
      }

   private:
      IntervalIndexType m_IntervalIdx;
   };

   // user defined loads, keyed by span/girder 
   std::map<CUserLoadKey,std::vector<UserPointLoad>> m_PointLoads;
   std::map<CUserLoadKey,std::vector<UserDistributedLoad>> m_DistributedLoads;
   std::map<CUserLoadKey,std::vector<UserMomentLoad>> m_MomentLoads;

   bool                        m_bUserLoadsValidated;

   mutable std::map<Float64,Float64> m_LeftSlabEdgeOffset;
   mutable std::map<Float64,Float64> m_RightSlabEdgeOffset;
   Float64 GetSlabEdgeOffset(std::map<Float64, Float64>& slabEdgeOffset, WBFL::GenericBridge::BridgeSide side, Float64 Xb) const;
   Float64 GetCurbOffset(WBFL::GenericBridge::BridgeSide side, Float64 Xb) const;

   // Stability Modeling
   mutable std::map<CSegmentKey, WBFL::Stability::Girder> m_LiftingStabilityModels;
   mutable std::map<CSegmentKey, WBFL::Stability::Girder> m_HaulingStabilityModels;
   mutable std::map<CSegmentKey,WBFL::Stability::LiftingStabilityProblem> m_LiftingStabilityProblems;
   mutable std::map<CSegmentKey,WBFL::Stability::HaulingStabilityProblem> m_HaulingStabilityProblems;
   mutable WBFL::Stability::LiftingStabilityProblem m_LiftingDesignStabilityProblem;
   mutable WBFL::Stability::HaulingStabilityProblem m_HaulingDesignStabilityProblem;
   void ConfigureSegmentStabilityModel(const CSegmentKey& segmentKey,IntervalIndexType intervalIdx,WBFL::Stability::Girder* pGirder) const;
   void ConfigureSegmentLiftingStabilityProblem(const CSegmentKey& segmentKey,bool bUseConfig,const HANDLINGCONFIG& handlingConfig,std::shared_ptr<ISegmentLiftingDesignPointsOfInterest> pPoiD,WBFL::Stability::LiftingStabilityProblem* problem) const;
   void ConfigureSegmentHaulingStabilityProblem(const CSegmentKey& segmentKey,bool bUseConfig,const HANDLINGCONFIG& handlingConfig,std::shared_ptr<ISegmentHaulingDesignPointsOfInterest> pPoiD,WBFL::Stability::HaulingStabilityProblem* problem) const;

   void Invalidate( Uint16 level );

   /// @param location the input that the Status Center opens to correct the error. Most of these errors come from the layout of the piers.
   [[noreturn]] void ReportBridgeError(const std::_tstring& message,
      const WBFL::EAF::InputLocation& location = PGS::MakeLocation(PGS::InputPart::Bridge, BRIDGEDLG_PAGE_FRAMING)) const;
   [[noreturn]] void ReportGeometryError(const WBFL::COGO::XCoordGeom& e) const;

   // Discards everything that is built from the input. The items in the Status Center stay.
   void DiscardModel();
   Uint16 Validate( Uint16 level );
   bool BuildCogoModel();
   bool BuildBridgeModel();
   bool BuildGirders();
   void ValidateGirders();

   // helper functions for building the bridge model
   bool LayoutPiers();
   void CheckSkewAngles(const CBridgeDescription2& bridgeDesc) const;
   Float64 GetDistanceFromStartOfSegment(const CSegmentKey& segmentKey,const WBFL::Geometry::Point2d& pntLocation) const;
   void CheckSegmentLengths(const CBridgeDescription2& bridgeDesc);
   bool LayoutSsmHaunches();
   std::vector<Float64> GetHaunchDepth4ADimInput(const CPrecastSegmentData* pSegment);
   void UpdateStrands(const CPrecastSegmentData& input);
   std::vector<WBFL::Geometry::Point2d> CreateStrandProfile(const CSegmentKey& segmentKey, std::vector<WBFL::Geometry::Point2d> profile) const;
   CSegmentKey GetExistingSegment(const CSegmentKey& segmentKey) const;
   const WBFL::GenericBridge::SuperstructureMember& GetMemberModel(const CGirderKey& girderKey) const;
   const WBFL::GenericBridge::GirderSegment& GetSegmentModel(const CSegmentKey& segmentKey) const;
   const WBFL::GenericBridge::Tendon& GetTendonModel(const CGirderKey& girderKey, DuctIndexType ductIdx) const;
   const WBFL::GenericBridge::Tendon& GetTendonModel(const CSegmentKey& segmentKey, DuctIndexType ductIdx) const;
   const WBFL::GenericBridge::RailingSystem& GetRailingSystemModel(pgsTypes::TrafficBarrierOrientation orientation) const;
   WBFL::GenericBridgeTools::BridgePlanGeometry GetPlanGeometry() const;
   Float64 GetOffsetFromStation(Float64 station, const WBFL::GenericBridgeTools::BridgePlanGeometry::StationOffset& point) const;
   std::vector<WBFL::Geometry::Point2d> GetStrandPoints(const pgsPointOfInterest& poi, pgsTypes::StrandType strandType, const GDRCONFIG* pConfig = nullptr) const;
   CSegmentStrands::Row GetStrandRow(const pgsPointOfInterest& poi, RowIndexType rowIdx, pgsTypes::StrandType strandType) const;
   std::vector<CSegmentStrands::Row> GetStrandRows(const pgsPointOfInterest& poi, StrandIndexType nStrands, pgsTypes::StrandType strandType) const;
   CSegmentStrands::DebondSection GetStrandDebondSection(const CSegmentKey& segmentKey, pgsTypes::MemberEndType endType, SectionIndexType sectionIdx, pgsTypes::StrandType strandType) const;
   CHarpedStrandOffsetCalculator CreateHarpedStrandOffsetCalculator(const CSegmentKey& segmentKey, pgsTypes::MemberEndType endType, bool isEnd, const ConfigStrandFillVector& fill) const;
   CHarpedStrandOffsetCalculator CreateHarpedStrandOffsetCalculator(LPCTSTR strGirderName, pgsTypes::AdjustableStrandType adjType, pgsTypes::MemberEndType endType, bool isEnd, Float64 Hg, const ConfigStrandFillVector& fill) const;
   CStrandFillPattern GetStrandFillPattern(const CSegmentKey& segmentKey, pgsTypes::StrandType strandType) const;
   CStrandFillPattern GetStrandFillPattern(LPCTSTR strGirderName, pgsTypes::StrandType strandType) const;
   void UpdatePrestressing(GroupIndexType groupIdx,GirderIndexType girderIdx,SegmentIndexType segmentIdx);

   // functions for building the new CBridgeGeometry model
   bool BuildBridgeGeometryModel();

   // Functions to validate points of interest for precast segments
   void ValidatePointsOfInterest(const CGirderKey& girderKey);
   void LayoutPointsOfInterest(const CGirderKey& girderKey);
   void LayoutSpanPoi(const CSpanKey& spanKey,Uint16 nPnts);
   void LayoutRegularPoi(const CSegmentKey& segmentKey,Uint16 nPnts,Float64 segmentOffset);
   void LayoutSpecialPoi(const CSegmentKey& segmentKey,Float64 segmentOffset);
   void LayoutEndSizePoi(const CSegmentKey& segmentKey,Float64 segmentOffset);
   void LayoutHarpingPointPoi(const CSegmentKey& segmentKey,Float64 segmentOffset);
   void LayoutPrestressTransferAndDebondPoi(const CSegmentKey& segmentKey,Float64 segmentOffset);
   void LayoutPoiForPrecastDiaphragmLoads(const CSegmentKey& segmentKey,Float64 segmentOffset);
   void LayoutPoiForIntermediateDiaphragmLoads(const CSpanKey& spanKey);
   void LayoutPoiForShear(const CSegmentKey& segmentKey,Float64 segmentOffset);
   void LayoutPoiForSlabCastingRegions(const CGirderKey& girderKey);
   void LayoutPoiForSlabBarCutoffs(const CGirderKey& girderKey);
   void LayoutPoiForSegmentBarCutoffs(const CSegmentKey& segmentKey,Float64 segmentOffset);
   void LayoutPoiForHandling(const CSegmentKey& segmentKey);
   void LayoutPoiForSectionChanges(const CSegmentKey& segmentKey);
   void LayoutPoiForTemporarySupports(const CSegmentKey& segmentKey);
   void LayoutPoiForPiers(const CSegmentKey& segmentKey);
   void LayoutPoiForTendons(const CGirderKey& girderKey);


   void LayoutLiftingPoi(const CSegmentKey& segmentKey,Uint16 nPnts);
   void LayoutHaulingPoi(const CSegmentKey& segmentKey,Uint16 nPnts);
   void LayoutHandlingPoi(IntervalIndexType intervalIdx,const CSegmentKey& segmentKey, Uint16 nPnts, PoiAttributeType attrib,pgsPoiMgr* pPoiMgr) const;
   void LayoutHandlingPoi(const CSegmentKey& segmentKey, Uint16 nPnts, Float64 leftOverhang, Float64 rightOverhang, PoiAttributeType attrib, PoiAttributeType supportAttribute,PoiAttributeType poiReference,pgsPoiMgr* pPoiMgr) const;

   void CheckBridge();

   Float64 GetHalfElevation(const pgsPointOfInterest& poi) const; // returns location of half height of composite girder

   std::shared_ptr<const WBFL::COGO::Alignment> GetAlignment() const;
   std::shared_ptr<const WBFL::COGO::Profile> GetProfile() const;
   WBFL::Geometry::ShapeProperties GetBarrierProperties(pgsTypes::TrafficBarrierOrientation orientation) const;

   void InvalidateUserLoads();
   void ValidateUserLoads();
   void ValidatePointLoads();
   void ValidateDistributedLoads();
   void ValidateMomentLoads();

   ZoneIndexType GetPrimaryShearZoneIndexAtPoi(const pgsPointOfInterest& poi, const CShearData2* pShearData) const;
   const CShearZoneData2* GetPrimaryShearZoneDataAtPoi(const pgsPointOfInterest& poi, const CShearData2* pShearData) const;
   ZoneIndexType GetPrimaryZoneIndex(const CSegmentKey& segmentKey, const CShearData2* pShearData, ZoneIndexType zone) const;

   ZoneIndexType GetHorizInterfaceShearZoneIndexAtPoi(const pgsPointOfInterest& poi, const CShearData2* pShearData) const;
   const CHorizontalInterfaceZoneData* GetHorizInterfaceShearZoneDataAtPoi(const pgsPointOfInterest& poi, const CShearData2* pShearData) const;
   ZoneIndexType GetHorizInterfaceZoneIndex(const CSegmentKey& segmentKey, const CShearData2* pShearData, ZoneIndexType zone) const;

   Float64 GetPrimarySplittingAv(const CSegmentKey& segmentKey,Float64 start,Float64 end, const CShearData2* pShearData) const;


   // Cache shear data - copies are expensive
   void InvalidateStirrupData();
   const CShearData2* GetShearData(const CSegmentKey& segmentKey) const;
   ZoneIndexType GetHorizInterfaceZoneCount(const CSegmentKey& segmentKey,const CShearData2* pShearData) const;


   typedef std::map<CSegmentKey, CShearData2> ShearDataMap;
   typedef ShearDataMap::const_iterator ShearDataIterator;
   mutable ShearDataMap  m_ShearData;

   mutable bool m_bDeckParametersValidated;
   mutable Float64 m_DeckSurfaceArea;
   mutable Float64 m_DeckVolume;
   void ValidateDeckParameters() const;
   void InvalidateDeckParameters();

   std::pair<Float64,Float64> GetSlabOverhangs(Float64 Xb) const; // left, right
   Float64 ConvertSegmentToBridgeLineCoordinate(const CSegmentKey& segmentKey,Float64 Xs) const;
   Float64 GetGrossSlabDepth() const;
   Float64 GetCastDepth() const;
   Float64 GetPanelDepth() const;
   Float64 GetSlabOverhangDepth(pgsTypes::SideType side) const;


   // Methods that return simple properties without data validation
   // Generally called during validation so as not to cause re-entry into the validation loop
   SpanIndexType GetSpanCount_Private() const;
   PierIndexType GetPierCount_Private() const;
   Float64 GetIxy_Private(pgsTypes::SectionPropertyType spType, IntervalIndexType intervalIdx, const pgsPointOfInterest& poi) const;

   StrandIndexType GetNextNumStraightStrands(const CSegmentKey& segmentKey,StrandIndexType curNum) const;
   StrandIndexType GetNextNumStraightStrands(LPCTSTR strGirderName,StrandIndexType curNum) const;
   StrandIndexType GetNextNumHarpedStrands(const CSegmentKey& segmentKey,StrandIndexType curNum) const;
   StrandIndexType GetNextNumHarpedStrands(LPCTSTR strGirderName,StrandIndexType curNum) const;
   StrandIndexType GetNextNumTempStrands(const CSegmentKey& segmentKey,StrandIndexType curNum) const;
   StrandIndexType GetNextNumTempStrands(LPCTSTR strGirderName,StrandIndexType curNum) const;
   StrandIndexType GetPrevNumStraightStrands(const CSegmentKey& segmentKey,StrandIndexType curNum) const;
   StrandIndexType GetPrevNumStraightStrands(LPCTSTR strGirderName,StrandIndexType curNum) const;
   StrandIndexType GetPrevNumHarpedStrands(const CSegmentKey& segmentKey,StrandIndexType curNum) const;
   StrandIndexType GetPrevNumHarpedStrands(LPCTSTR strGirderName,StrandIndexType curNum) const;
   StrandIndexType GetPrevNumTempStrands(const CSegmentKey& segmentKeyr,StrandIndexType curNum) const;
   StrandIndexType GetPrevNumTempStrands(LPCTSTR strGirderName,StrandIndexType curNum) const;



   Float64 GetAsTensionSideOfGirder(const pgsPointOfInterest& poi,bool bDevAdjust,bool bTensionTop) const;
   Float64 GetApsInHalfDepth(const pgsPointOfInterest& poi,DevelopmentAdjustmentType devAdjust,bool bBottomHalf, const GDRCONFIG* pConfig=nullptr) const;
   Float64 GetAverageTransferApsHalfDepth(const pgsPointOfInterest& poi, bool bBottomHalf, const GDRCONFIG* pConfig=nullptr) const;

   Float64 GetGirderAptTensionSide(const pgsPointOfInterest& poi,bool bTensionTop) const;
   Float64 GetSegmentAptTensionSide(const pgsPointOfInterest& poi, bool bTensionTop) const;

   Float64 GetAsDeckMats(const pgsPointOfInterest& poi,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory,bool bTopMat,bool bBottomMat) const;
   Float64 GetLocationDeckMats(const pgsPointOfInterest& poi,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory,bool bTopMat,bool bBottomMat) const;
   void GetDeckMatData(const pgsPointOfInterest& poi,pgsTypes::DeckRebarBarType barType,pgsTypes::DeckRebarCategoryType barCategory,bool bTopMat,bool bBottomMat,bool bAdjForDevLength,Float64* pAs,Float64* pYb) const;

   WBFL::Geometry::ShapeProperties GetShapeProperties(pgsTypes::SectionPropertyType sectPropType,IntervalIndexType intervalIdx,const pgsPointOfInterest& poi,Float64 Ecgdr) const;
   Float64 GetCutLocation(const pgsPointOfInterest& poi) const;


   WBFL::Geometry::Point2d GetSlabEdgePoint(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,WBFL::GenericBridge::BridgeSide side,pgsTypes::PlanCoordinateType pcType) const;
   WBFL::Geometry::Point3d GetSlabEdgePoint3d(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,WBFL::GenericBridge::BridgeSide side,pgsTypes::PlanCoordinateType pcType) const;
   WBFL::Geometry::Point2d GetCurbLinePoint(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,WBFL::GenericBridge::BridgeSide side,pgsTypes::PlanCoordinateType pcType) const;
   WBFL::Geometry::Point3d GetCurbLinePoint3d(Float64 station, const std::optional<WBFL::COGO::Direction>& direction,WBFL::GenericBridge::BridgeSide side,pgsTypes::PlanCoordinateType pcType) const;

   std::shared_ptr<WBFL::Math::Function> CreateGirderProfile(const CSplicedGirderData* pGirder) const;
   std::shared_ptr<WBFL::Math::Function> CreateGirderBottomFlangeProfile(const CSplicedGirderData* pGirder) const;
   std::shared_ptr<WBFL::Math::Function> CreateGirderProfile(const CSplicedGirderData* pGirder,bool bGirderProfile) const;
   void GetSegmentRange(const CSegmentKey& segmentKey,Float64* pXStart,Float64* pXEnd) const;

   Float64 ConvertSegmentDuctOffsetToDuctElevation(const CSegmentKey& segmentKey, const CPrecastSegmentData* pSegment, Float64 Xs, Float64 offset, pgsTypes::FaceType offsetType) const;

   Float64 ConvertDuctOffsetToDuctElevation(const CGirderKey& girderKey,const CSplicedGirderData* pGirder,Float64 Xg,Float64 offset,CDuctGeometry::OffsetType offsetType) const;
   std::vector<WBFL::Geometry::Point2d> CreateDuctCenterlinePoints(const CGirderKey& girderKey, const CSplicedGirderData* pGirder, const CLinearDuctGeometry& geometry) const;
   std::vector<WBFL::Geometry::Point2d> CreateDuctCenterlinePoints(const CGirderKey& girderKey, const CSplicedGirderData* pGirder, const CParabolicDuctGeometry& geometry) const;

   std::unique_ptr<WBFL::Math::CompositeFunction> CreateDuctCenterline(const CGirderKey& girderKey, const CSplicedGirderData* pGirder, const CLinearDuctGeometry& geometry) const;
   std::unique_ptr<WBFL::Math::CompositeFunction> CreateDuctCenterline(const CGirderKey& girderKey, const CSplicedGirderData* pGirder, const CParabolicDuctGeometry& geometry) const;

   SegmentIndexType GetSegmentIndex(const CSplicedGirderData* pGirder,Float64 Xb) const;
   std::pair<SegmentIndexType,WBFL::Geometry::Point2d> GetSegmentIndex(const CGirderKey& girderKey,const WBFL::Geometry::Line2d& line) const;

   SpanIndexType GetSpanIndex(Float64 Xb) const;
   const WBFL::GenericBridge::Pier& GetPierModel(PierIndexType pierIdx) const;
   std::shared_ptr<const WBFL::COGO::GirderLine> GetGirderLine(const CSegmentKey& segmentKey) const;
   std::shared_ptr<const WBFL::COGO::PierLine> GetPierLine(PierIndexType pierIdx) const;

   // Moves points from the local coordinate system of the bridge model to the coordinate system that a caller asks for
   WBFL::Geometry::Point2d ToPlanCoordinates(WBFL::Geometry::Point2d localPoint, pgsTypes::PlanCoordinateType pcType) const;
   std::vector<WBFL::Geometry::Point2d> ToPlanCoordinates(std::vector<WBFL::Geometry::Point2d> localPoints, pgsTypes::PlanCoordinateType pcType) const;

   // The shape is made once for each cut, and kept in the container
   std::shared_ptr<WBFL::Geometry::Shape> GetTrafficBarrierShape(WBFL::GenericBridge::BridgeSide side, Float64 station, const std::optional<WBFL::COGO::Direction>& direction, ShapeContainer& shapes) const;

   std::shared_ptr<const WBFL::COGO::PierLine> GetTemporarySupportLine(SupportIndexType tsIdx) const;
   std::pair<std::shared_ptr<const WBFL::COGO::PierLine>,std::shared_ptr<const WBFL::COGO::PierLine>> GetSupports(const CSegmentKey& segmentKey) const;

   const GirderLibraryEntry* GetGirderLibraryEntry(const CGirderKey& girderKey) const;
   GroupIndexType GetGirderGroupAtPier(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace) const;

   INCREMENTALRELAXATIONDETAILS GetIncrementalRelaxationDetails(Float64 fpi,const WBFL::Materials::PsStrand* pStrand,Float64 tStart,Float64 tEnd,Float64 tStress) const;

   /// Returns true if strands are engaged with the precast segment in the specified interval and location
   ///
   /// Strands are not considered to be engaged if the are off the segment, not yet installed, or have been removed as in the case of temporary strands
   bool AreStrandsEngaged(IntervalIndexType intervalIdx, const pgsPointOfInterest& poi, pgsTypes::StrandType strandType,const GDRCONFIG* pConfig) const;

   Float64 GetSuperstructureDepth(PierIndexType pierIdx) const;

   bool GirderLineIntersect(const CGirderKey& girderKey,const WBFL::Geometry::Line2d& pLine,SegmentIndexType segIdxHint,SegmentIndexType* pSegIdx,Float64* pXs) const;
   bool SegmentLineIntersect(const CSegmentKey& segmentKey,const WBFL::Geometry::Line2d& pLine,Float64* pXs) const;

   Float64 ComputePierDiaphragmHeight(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace) const;
   Float64 ComputePierDiaphragmWidth(PierIndexType pierIdx,pgsTypes::PierFaceType pierFace) const;
   Float64 ComputePierDiaphragmWidth(const CPierData2& pierData, pgsTypes::PierFaceType pierFace) const;

   WBFL::LRFD::REBARDEVLENGTHDETAILS GetRebarDevelopmentLengthDetails(const CSegmentKey& segmentKey, const WBFL::GenericBridge::Rebar& rebar, pgsTypes::ConcreteType type, Float64 fc, bool isFct, Float64 Fct, Float64 distFromBottom, bool bEpoxyCoated, bool bMeetsCoverRequirements) const;
   WBFL::LRFD::REBARDEVLENGTHDETAILS GetRebarDevelopmentLengthDetails(const CSegmentKey& segmentKey, WBFL::Materials::Rebar::Size size, Float64 Ab, Float64 db, Float64 fy, pgsTypes::ConcreteType type, Float64 fc, bool isFct, Float64 Fct, Float64 distFromBottom, bool bEpoxyCoated, bool bMeetsCoverRequirements) const;

   Float64 GetOverallHeight(const pgsPointOfInterest& poi) const;

   const WBFL::Math::LinearFunction& GetGirderTopChordElevationFunction(const CSegmentKey& segmentKey) const;
   void ValidateGirderTopChordElevation(const CGirderKey& girderKey) const;
   void ValidateGirderTopChordElevationADimInput(const CGirderKey& girderKey,const CBridgeDescription2* pBridgeDesc,std::map<CSegmentKey,WBFL::Math::LinearFunction>* pFunctions) const;
   void ValidateGirderTopChordElevationDirectHaunchInput(const CGirderKey& girderKey,const CBridgeDescription2* pBridgeDesc,std::map<CSegmentKey,WBFL::Math::LinearFunction>* pFunctions) const;
   mutable std::map<CSegmentKey,WBFL::Math::LinearFunction> m_GirderTopChordElevationFunctions; // linear functions that represent the top girder chord elevations

   // Common function to return bearing elevation details at bearings or at girder edges
   enum BearingElevLocType { batBearings, batGirderEdges };
   std::vector<BearingElevationDetails> GetBearingElevationDetails_Generic(PierIndexType pierIdx,pgsTypes::PierFaceType face, BearingElevLocType locType,GirderIndexType gdrIdx,bool bIgnoreUnrecoverableDeformations) const;

   std::vector<IntermediateDiaphragm> GetCastInPlaceDiaphragms(const CSpanKey& spanKey, bool bLocationOnly) const;
   Float64 GetHalfElevation(Float64 gdrHeight, Float64 deckThickness) const;

   std::vector<WBFL::Geometry::Point2d> GetSlabPerimeter(PierIndexType startPierIdx, Float64 Xstart, PierIndexType endPierIdx, Float64 Xend, IndexType nPoints, pgsTypes::PlanCoordinateType pcType, const CCastDeckActivity* pActivity) const;

   // Gets the segment lifting loop locations, taking into account bad input. Returns Left and Right locations
   std::pair<Float64, Float64> GetSegmentLiftingLoopLocations(const CSegmentKey& segmentKey) const;
   // Gets the segment bunk point locations, taking into account bad input. Returns Trailing (first) and Leading (second) locations
   std::pair<Float64, Float64> GetSegmentBunkPointLocations(const CSegmentKey& segmentKey) const;

   // Orientation of girder segments. cached from bridge geometry model builder
   GirderOrientationCollection  m_GirderOrientationCollection;

   std::tuple<Float64, Float64, Float64> GetTransverseRebarProperties(const WBFL::Materials::Rebar* pRebar) const;
};
