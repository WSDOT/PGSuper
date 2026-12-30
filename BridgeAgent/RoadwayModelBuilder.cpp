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
#include "RoadwayModelBuilder.h"
#include <PGSuperTypes.h>
#include <IFace/Project.h>
#include <IFace/ExtendUI.h>
#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/PierData2.h>
#include <PsgLib/PGSExceptions.h>
#include <MathEx.h>
#include <Units/Convert.h>

namespace PGS::Roadway
{
   // these are inside of the namespace because other headers have global names that are the same
   using WBFL::COGO::COGO;
   using WBFL::COGO::ProfilePoint;
   using WBFL::COGO::TransitionCurveType;
   using WBFL::Geometry::Point2d;
   using SlopeType = WBFL::COGO::SurfaceTemplateSegment::SlopeType;

   // IDs of the points of a straight alignment, and of a profile without curves
   static constexpr IDType StartPointID = 20000;
   static constexpr IDType EndPointID = 20001;

   static constexpr Float64 TangentLength = 100.0; // length of a tangent that has only a direction. Any length would do.

   RoadwayModelBuilder::RoadwayModelBuilder(const AlignmentData2& alignment, const ProfileData2& profile, const RoadwaySectionData& sections, ReportProblem reportProblem) :
      m_AlignmentData(alignment), m_ProfileData(profile), m_SectionData(sections), m_ReportProblem(reportProblem)
   {
   }

   std::shared_ptr<WBFL::COGO::Model> RoadwayModelBuilder::CreateModel(const CBridgeDescription2& bridge)
   {
      m_Model = std::make_shared<WBFL::COGO::Model>();
      m_NextPointID = 0;
      m_HorizontalCurveKeys.clear();
      m_VerticalCurveKeys.clear();

      m_Model->StoreAlignment(AlignmentID);
      m_Model->StoreProfile(ProfileID);
      m_Model->AttachProfileToAlignment(ProfileID, AlignmentID);

      AddAlignment();
      AddProfile();
      AddSurface(bridge); // last, because its length depends on the alignment and the profile

      return std::move(m_Model);
   }

   void RoadwayModelBuilder::AddAlignment()
   {
      if (!m_AlignmentData.CompoundCurves.empty())
      {
         AddHorizontalCurves();
         return;
      }

      m_Model->StorePoint(StartPointID, 0, 0);
      m_Model->LocateByDistanceAndDirection(EndPointID, StartPointID, TangentLength, m_AlignmentData.Direction, 0.0);
      m_Model->StorePathSegment(0, StartPointID, EndPointID);
      m_Model->AppendElementToAlignment(AlignmentID, WBFL::COGO::Model::PathElementType::Segment, 0);
      m_Model->SetAlignmentReferenceStation(AlignmentID, 0.0);
   }

   void RoadwayModelBuilder::AddAlignmentPoint(const Point2d& point)
   {
      m_Model->StorePoint(m_NextPointID, point);
      m_Model->AppendElementToAlignment(AlignmentID, WBFL::COGO::Model::PathElementType::Point, m_NextPointID);
      m_NextPointID++;
   }

   // Station of a point on the back tangent of the first curve, before the curve starts
   static Float64 GetStartStation(const CompoundCurveData& curve, Float64 backTangent)
   {
      if (IsZero(curve.Radius)) return curve.PIStation - TangentLength;

      ATLASSERT(MIN_CURVE_RADIUS <= curve.Radius);
      Float64 delta = curve.FwdTangent; // it is the central angle, unless it was entered as a bearing
      if (curve.bFwdTangent)
      {
         delta -= backTangent;
         while (delta < 0) delta += PI_OVER_2;
         while (M_PI <= delta) delta -= M_PI;
      }

      // 1.5 is somewhat arbitrary, but it ensures that the point is on the back tangent
      const Float64 T = curve.Radius * tan(fabs(delta) / 2);
      return curve.PIStation - 1.5 * T;
   }

   void RoadwayModelBuilder::AddHorizontalCurves()
   {
      const auto& curves = m_AlignmentData.CompoundCurves;

      Point2d pbt(0, 0); // point on the back tangent. The alignment starts at (0,0).
      Float64 back_tangent = m_AlignmentData.Direction;

      // Station of pbt. It is the end of the previous curve, and is compared with the start of the next curve.
      Float64 pbt_station = GetStartStation(curves.front(), back_tangent);

      for (IndexType curveIdx = 0; curveIdx < curves.size(); curveIdx++)
      {
         const auto& curve_data = curves[curveIdx];
         const IDType curveID = (IDType)(curveIdx + 1); // also the number of the curve in the messages
         const Float64 pi_station = curve_data.PIStation;
         const bool isFirst = curveIdx == 0;

         // the user enters either the bearing of the forward tangent or the central angle
         const Float64 fwd_tangent = curve_data.bFwdTangent ? curve_data.FwdTangent : back_tangent + curve_data.FwdTangent;

         if (IsZero(curve_data.Radius))
         {
            // this is just a PI point (no curve)
            if (isFirst) AddAlignmentPoint(pbt);

            // If the distance is zero, the PI is at the end of the previous curve, and there is nothing to add
            Point2d pi = pbt;
            const Float64 distance = pi_station - pbt_station;
            const Float64 tolerance = WBFL::Units::ConvertToSysUnits(0.009, WBFL::Units::Measure::Feet); // input accuracy is 0.01 ft
            if (!IsZero(distance, tolerance))
            {
               pi = COGO::LocateByDistanceAndDirection(pbt, distance, back_tangent, 0.0);
               if (pi != pbt) AddAlignmentPoint(pi);
            }

            // the last tangent needs a second point
            if (curveIdx == curves.size() - 1) AddAlignmentPoint(COGO::LocateByDistanceAndDirection(pi, TangentLength, fwd_tangent, 0.0));

            if (isFirst) m_Model->SetAlignmentReferenceStation(AlignmentID, pi_station - TangentLength);

            pbt = pi;
            pbt_station = pi_station;
            back_tangent = fwd_tangent;
            continue;
         }

         // a real curve
         ATLASSERT(MIN_CURVE_RADIUS <= curve_data.Radius);
         const auto pi = COGO::LocateByDistanceAndDirection(pbt, pi_station - pbt_station, back_tangent, 0.0);

         if (IsZero(fabs(back_tangent - fwd_tangent)) || IsEqual(fabs(back_tangent - fwd_tangent), M_PI))
         {
            std::_tostringstream os;
            os << _T("The central angle of horizontal curve ") << curveID << _T(" is 0 or 180 degrees, so the curve can't be modeled. Correct the forward tangent or delete the curve.");
            m_ReportProblem(PGS::Severity::Error, _T("PGS.Alignment.HorizontalCurveAngle"), os.str(), ALIGNMENTDLG_PAGE_HORIZONTAL_ALIGNMENT);

            // Nothing is calculated until the alignment is corrected. With only a point at the PI, the results would be for another alignment.
            PGS_THROW_UNWIND(ModelHasErrors, os.str());
         }

         // the distance to the point on the forward tangent doesn't matter, so use the radius for simplicity
         const auto pft = COGO::LocateByDistanceAndDirection(pi, curve_data.Radius, fwd_tangent, 0.0);

         const IDType pbtID = m_NextPointID++;
         const IDType piID = m_NextPointID++;
         const IDType pftID = m_NextPointID++;
         m_Model->StorePoint(pbtID, pbt);
         m_Model->StorePoint(piID, pi);
         m_Model->StorePoint(pftID, pft);
         m_Model->StoreCompoundCurve(curveID, pbtID, piID, pftID, curve_data.Radius, curve_data.EntrySpiral, TransitionCurveType::Clothoid, curve_data.ExitSpiral, TransitionCurveType::Clothoid);

         std::shared_ptr<WBFL::COGO::CompoundCurve> curve;
         Float64 T, L;
         try
         {
            curve = m_Model->CreateCompoundCurve(curveID);
            T = curve->GetBackTangentLength();
            L = curve->GetTotalLength();
         }
         catch (const WBFL::COGO::XCoordGeom&)
         {
            std::_tostringstream os;
            os << _T("Horizontal curve ") << curveID << _T(" can't be modeled. Check its radius, its central angle, and that the spirals aren't too long for the curve.");
            m_ReportProblem(PGS::Severity::Error, _T("PGS.Alignment.HorizontalCurveInvalid"), os.str(), ALIGNMENTDLG_PAGE_HORIZONTAL_ALIGNMENT);

            // Without this curve, the bridge would be on another alignment. There must not be any results for it.
            PGS_THROW_UNWIND(ModelHasErrors, os.str());
         }

         m_Model->AppendElementToAlignment(AlignmentID, WBFL::COGO::Model::PathElementType::CompoundCurve, curveID);
         m_HorizontalCurveKeys.emplace(m_HorizontalCurveKeys.size(), std::make_pair(curveIdx, curveID));

         // Make sure this curve and the previous curve don't overlap
         const Float64 ts_station = pi_station - T;
         if (!isFirst && ts_station < pbt_station)
         {
            std::_tostringstream os;
            os << _T("Horizontal curve ") << curveID << _T(" begins before curve ") << (curveID - 1) << _T(" ends. ");
            if (IsEqual(ts_station, pbt_station, WBFL::Units::ConvertToSysUnits(0.01, WBFL::Units::Measure::Feet)))
            {
               // The input accuracy is 0.01 ft. Move this curve so it starts where the previous curve ends. Only the next
               // curve is located from it. The curve in the model isn't moved.
               const auto ts = curve->GetTS();
               curve->Offset(pbt.X() - ts.X(), pbt.Y() - ts.Y());

               os << _T("Curve ") << curveID << _T(" has been adjusted.");
               m_ReportProblem(PGS::Severity::Warning, _T("PGS.Alignment.HorizontalCurveAdjusted"), os.str(), ALIGNMENTDLG_PAGE_HORIZONTAL_ALIGNMENT);
            }
            else
            {
               os << _T("Correct the curve data before proceeding");
               m_ReportProblem(PGS::Severity::Error, _T("PGS.Alignment.HorizontalCurveOverlap"), os.str(), ALIGNMENTDLG_PAGE_HORIZONTAL_ALIGNMENT);
            }
         }

         if (isFirst) m_Model->SetAlignmentReferenceStation(AlignmentID, ts_station);

         // the end of this curve is the point on the back tangent of the next curve
         back_tangent = fwd_tangent;
         pbt = curve->GetST();
         pbt_station = pi_station - T + L;
      }
   }

   void RoadwayModelBuilder::AddProfile()
   {
      if (!m_ProfileData.VertCurves.empty())
      {
         AddVerticalCurves();
         return;
      }

      m_Model->StoreProfilePoint(StartPointID, m_ProfileData.Station, m_ProfileData.Elevation);
      m_Model->StoreProfilePoint(EndPointID, m_ProfileData.Station + TangentLength, m_ProfileData.Elevation + m_ProfileData.Grade * TangentLength);
      m_Model->StoreProfileSegment(0, StartPointID, EndPointID);
      m_Model->AppendElementToProfile(ProfileID, WBFL::COGO::Model::ProfileElementType::Segment, 0);
   }

   void RoadwayModelBuilder::AddVerticalCurves()
   {
      const auto& curves = m_ProfileData.VertCurves;

      // point on the back grade
      Float64 pbg_station = m_ProfileData.Station;
      Float64 pbg_elevation = m_ProfileData.Elevation;
      Float64 entry_grade = m_ProfileData.Grade;

      Float64 prev_EVC = pbg_station; // end of the previous curve
      IDType pointID = 0;

      for (IndexType curveIdx = 0; curveIdx < curves.size(); curveIdx++)
      {
         const auto& curve_data = curves[curveIdx];
         const IDType curveID = (IDType)(curveIdx + 1); // also the number of the curve in the messages
         const bool isLast = curveIdx == curves.size() - 1;

         // if L2 is zero, the curve is symmetrical, and L1 is its full length
         Float64 L1 = curve_data.L1;
         Float64 L2 = curve_data.L2;
         if (IsZero(L2))
         {
            L1 /= 2;
            L2 = L1;
         }

         if (curveIdx == 0 && IsEqual(pbg_station, curve_data.PVIStation))
         {
            // it is a common input "mistake" to start with the PVI of the first curve...
            // project the beginning point back
            pbg_station -= 2 * L1;
            pbg_elevation -= 2 * L1 * entry_grade;
            prev_EVC = pbg_station;
         }

         const Float64 pvi_station = curve_data.PVIStation;
         const Float64 pvi_elevation = pbg_elevation + entry_grade * (pvi_station - pbg_station);

         if (IsZero(L1) && IsZero(L2))
         {
            // this is OK, as it creates a profile point. It isn't common, so warn the user.
            std::_tostringstream os;
            os << _T("Vertical curve ") << curveID << _T(" is a zero length curve.");
            m_ReportProblem(PGS::Severity::Warning, _T("PGS.Alignment.VerticalCurveZeroLength"), os.str(), ALIGNMENTDLG_PAGE_PROFILE);
         }

         // point on the forward grade
         const Float64 forward_length = isLast ? TangentLength : L2;
         const Float64 pfg_station = pvi_station + forward_length;
         const Float64 pfg_elevation = pvi_elevation + curve_data.ExitGrade * forward_length;

         // Sometimes users enter the BVC as the start point, and the numbers work out such that it differs by 0.01 ft
         const Float64 BVC = pvi_station - L1;
         const Float64 EVC = pvi_station + L2;
         const Float64 tolerance = WBFL::Units::ConvertToSysUnits(0.006, WBFL::Units::Measure::Feet);
         if (IsLT(BVC, prev_EVC, tolerance) || IsLT(pvi_station, prev_EVC, tolerance) || IsLT(EVC, prev_EVC, tolerance))
         {
            std::_tostringstream os;
            if (curveIdx == 0)
               os << _T("Vertical Curve ") << curveID << _T(" begins before the profile reference point.");
            else
               os << _T("Vertical curve ") << curveID << _T(" begins before curve ") << (curveID - 1) << _T(" ends.");
            m_ReportProblem(PGS::Severity::Error, _T("PGS.Alignment.VerticalCurveOverlap"), os.str(), ALIGNMENTDLG_PAGE_PROFILE);
         }

         const IDType pbgID = pointID++;
         const IDType pviID = pointID++;
         const IDType pfgID = pointID++;
         m_Model->StoreProfilePoint(pbgID, pbg_station, pbg_elevation);
         m_Model->StoreProfilePoint(pviID, pvi_station, pvi_elevation);
         m_Model->StoreProfilePoint(pfgID, pfg_station, pfg_elevation);
         m_Model->StoreVerticalCurve(curveID, pbgID, pviID, pfgID, L1, L2);
         m_Model->AppendElementToProfile(ProfileID, WBFL::COGO::Model::ProfileElementType::VerticalCurve, curveID);
         m_VerticalCurveKeys.emplace(curveIdx, std::make_pair(curveIdx, curveID));

         // NOTE: this requires that the stations of the vertical curve are normalized. This might not be the case in the future.
         const auto curve = m_Model->CreateVerticalCurve(curveID);
         if (IsEqual(curve->GetEntryGrade(), curve->GetExitGrade()))
         {
            std::_tostringstream os;
            os << _T("Entry and exit grades are the same on curve ") << curveID;
            m_ReportProblem(PGS::Severity::Warning, _T("PGS.Alignment.VerticalCurveSameGrades"), os.str(), ALIGNMENTDLG_PAGE_PROFILE);
         }

         pbg_station = pvi_station;
         pbg_elevation = pvi_elevation;
         entry_grade = curve_data.ExitGrade;
         prev_EVC = EVC;
      }
   }

   std::pair<Float64, Float64> RoadwayModelBuilder::GetSurfaceStationRange(const CBridgeDescription2& bridge) const
   {
      // Want a reasonable start and end station where we can put our model and retain some numerical accuracy
      const Float64 bridge_length = bridge.GetLength();
      Float64 start = bridge.GetPier(0)->GetStation() - bridge_length;
      Float64 end = bridge.GetPier(bridge.GetPierCount() - 1)->GetStation() + bridge_length;

      const auto alignment = m_Model->CreateAlignment(AlignmentID);
      const auto normalize = [&](const WBFL::COGO::Station& station) { return alignment->ConvertToNormalizedStation(station).GetValue(); };

      if (const auto& elements = alignment->GetPathElements(); !elements.empty())
      {
         start = Min(start, normalize(alignment->StationAndOffset(elements.front()->GetStartPoint()).first));
         end = Max(end, normalize(alignment->StationAndOffset(elements.back()->GetEndPoint()).first));
      }

      if (const auto profile = alignment->FindProfile(ProfileID); profile && 0 < profile->GetProfileElementCount())
      {
         const auto& elements = profile->GetProfileElements();
         start = Min(start, normalize(elements.front()->GetStartPoint().GetStation()));
         end = Max(end, normalize(elements.back()->GetEndPoint().GetStation()));
      }

      if (!IsZero(m_AlignmentData.RefStation) || !IsZero(m_AlignmentData.xRefPoint) || !IsZero(m_AlignmentData.yRefPoint))
      {
         // we'll ignore the ref point at 0+00 (N 0, E 0)
         // this is the default and it probably means the user didn't input the values
         start = Min(start, m_AlignmentData.RefStation);
         end = Max(end, m_AlignmentData.RefStation);
      }

      return { start, end };
   }

   void RoadwayModelBuilder::AddSurface(const CBridgeDescription2& bridge)
   {
      // The total width of the surface is arbitrary. It is much wider than the bridge, so none of the points fall off the surface.
      const Float64 width = bridge.GetBridgeWidth() * 1.5;
      const auto [startStation, endStation] = GetSurfaceStationRange(bridge);

      if (m_SectionData.RoadwaySectionTemplates.empty())
         AddLevelSurface(width, startStation, endStation);
      else
         AddSurfaceFromTemplates(width, startStation, endStation);
   }

   void RoadwayModelBuilder::AddLevelSurface(Float64 width, Float64 startStation, Float64 endStation)
   {
      // two segments, with the alignment and the profile grade line at the ridge point between them
      m_Model->StoreSurface(SurfaceID, 2, 1, 1);
      m_Model->AttachSurfaceToProfile(SurfaceID, ProfileID);

      IndexType templateIdx = 0;
      for (const auto station : { startStation, endStation })
      {
         m_Model->AddSurfaceTemplate(SurfaceID, station);
         for (IndexType segmentIdx = 0; segmentIdx < 2; segmentIdx++)
         {
            m_Model->UpdateSurfaceTemplateSegment(SurfaceID, templateIdx, segmentIdx, width / 2, 0.0, SlopeType::Horizontal);
         }
         templateIdx++;
      }
   }

   void RoadwayModelBuilder::AddSurfaceFromTemplates(Float64 width, Float64 startStation, Float64 endStation)
   {
      m_Model->StoreSurface(SurfaceID, m_SectionData.NumberOfSegmentsPerSection, m_SectionData.AlignmentPointIdx, m_SectionData.ProfileGradePointIdx);
      m_Model->AttachSurfaceToProfile(SurfaceID, ProfileID);

      // Slopes that are measured from the alignment point have the opposite sign on its left side
      const bool isRelative = m_SectionData.slopeMeasure == RoadwaySectionData::RelativeToAlignmentPoint;
      const auto& templates = m_SectionData.RoadwaySectionTemplates;
      const bool isOnly = templates.size() == 1;

      IndexType templateIdx = 0;
      for (const auto& section : templates)
      {
         m_Model->AddSurfaceTemplate(SurfaceID, isOnly ? Min(section.Station, startStation) : section.Station);

         // the first and last segments are infinite. The interior segments are between the ridge points.
         IndexType segmentIdx = 0;
         m_Model->UpdateSurfaceTemplateSegment(SurfaceID, templateIdx, segmentIdx++, width, (isRelative ? -1 : 1) * section.LeftSlope, SlopeType::Horizontal);
         for (const auto& segment : section.SegmentDataVec)
         {
            const Float64 sign = isRelative && segmentIdx < m_SectionData.AlignmentPointIdx ? -1 : 1;
            m_Model->UpdateSurfaceTemplateSegment(SurfaceID, templateIdx, segmentIdx++, segment.Length, sign * segment.Slope, SlopeType::Horizontal);
         }
         m_Model->UpdateSurfaceTemplateSegment(SurfaceID, templateIdx, segmentIdx++, width, section.RightSlope, SlopeType::Horizontal);

         // The surface must cover the whole range of stations, so repeat the first and last sections at its ends.
         // An index is used for each copy.
         const bool isFirst = &section == &templates.front();
         const bool isLast = &section == &templates.back();
         if (isOnly || (isLast && section.Station < endStation))
         {
            m_Model->CopySurfaceTemplate(SurfaceID, templateIdx++, endStation);
         }
         else if (isFirst && startStation < section.Station)
         {
            m_Model->CopySurfaceTemplate(SurfaceID, templateIdx++, startStation);
         }

         templateIdx++;
      }
   }
}
