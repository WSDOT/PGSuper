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

#include "..\\WSDOTAgent\\StdAfx.h"
#include "CppUnitTest.h"
#include "..\BridgeAgent\RoadwayModelBuilder.h"
#include <IFace/RoadwayData.h>
#include <IFace/Project.h>
#include <psgLib/BridgeDescription2.h>
#include <psgLib/PGSExceptions.h>
#include <psgLib/PierData2.h>
#include <psgLib/DeckDescription2.h>
#include <Units/Convert.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using PGS::Roadway::RoadwayModelBuilder;

namespace PGSuperUnitTests
{
   // The coordinate geometry model of the alignment, the profile and the surface, from the input
   TEST_CLASS(RoadwayModelBuilderTests)
   {
   public:
      TEST_METHOD(AlignmentWithoutCurves_IsALine)
      {
         Input input;
         input.alignment.Direction = 0.25;
         Result result(input);
         Assert::AreEqual(_T(""), result.rules.c_str());
         Assert::AreEqual((IndexType)1, result.alignment->GetPathElementCount());
         Assert::IsTrue(result.builder.GetHorizontalCurveKeys().empty());
         Assert::IsTrue(result.alignment->LocatePoint(100.0, WBFL::COGO::OffsetType::Normal, 0.0, 0.0) == WBFL::Geometry::Point2d(100 * cos(0.25), 100 * sin(0.25)));
      }

      TEST_METHOD(Curve_StartsATangentLengthBeforeItsPI)
      {
         Input input;
         input.alignment.CompoundCurves = { Curve(1000, 0.2, 500) };
         Result result(input);
         Assert::AreEqual(_T(""), result.rules.c_str());
         Assert::AreEqual(1000 - Tangent(0.2, 500), result.alignment->GetReferenceStation().GetValue(), 0.0001);
      }

      // the tangent is entered as a bearing or as the angle from the back tangent
      TEST_METHOD(ForwardTangent_IsABearingOrAnAngle)
      {
         Input input;
         input.alignment.Direction = 0.3;
         input.alignment.CompoundCurves = { Curve(1000, 0.5, 500) };
         const auto bearing = Result(input).End();
         input.alignment.CompoundCurves.front().bFwdTangent = false;
         input.alignment.CompoundCurves.front().FwdTangent = 0.2;
         Assert::IsTrue(bearing == Result(input).End());
      }

      // the alignment has a kink where the curve ends
      TEST_METHOD(PIAtTheEndOfThePreviousCurve_StartsTheNextTangentThere)
      {
         Input input;
         input.alignment.CompoundCurves = { Curve(1000, 0.2, 500) };
         const auto curveEnd = Result(input).CurveEnd(0);

         const Float64 endStation = 1000 - Tangent(0.2, 500) + 0.2 * 500;
         for (const auto difference : { 0.0, 0.002 }) // up to 0.009 ft is the same point
         {
            input.alignment.CompoundCurves = { Curve(1000, 0.2, 500), Curve(endStation + difference, 0.4, 0) };
            Result result(input);
            Assert::AreEqual(_T(""), result.rules.c_str());
            Assert::IsTrue(result.End() == WBFL::Geometry::Point2d(curveEnd.X() + 100 * cos(0.4), curveEnd.Y() + 100 * sin(0.4)));
         }
      }

      // a model without the curve would be another alignment
      TEST_METHOD(CurveThatCantBeModeled_IsReportedAndStopsTheAnalysis)
      {
         AlignmentData2 alignment;
         alignment.CompoundCurves = { Curve(1000, 0.1, 500) };
         alignment.CompoundCurves.front().EntrySpiral = 400; // the angle of the spiral alone is 0.4
         Assert::AreEqual(_T("PGS.Alignment.HorizontalCurveInvalid"), RuleThatStopsTheAnalysis(alignment).c_str());
      }

      TEST_METHOD(CurveOf0Or180Degrees_IsReportedAndStopsTheAnalysis)
      {
         for (const auto angle : { 0.0, M_PI })
         {
            AlignmentData2 alignment;
            alignment.CompoundCurves = { Curve(1000, 0.2, 500), Curve(3000, 0.2 + angle, 500) };
            Assert::AreEqual(_T("PGS.Alignment.HorizontalCurveAngle"), RuleThatStopsTheAnalysis(alignment).c_str());
         }
      }

      TEST_METHOD(CurveThatStartsBeforeThePreviousCurveEnds_IsReported)
      {
         const Float64 T = Tangent(0.2, 500);
         const Float64 touching = 1000 - T + 0.2 * 500 + T; // PI of a second curve that starts where the first ends
         auto rules = [&](Float64 pi) {
            Input input;
            input.alignment.CompoundCurves = { Curve(1000, 0.2, 500), Curve(pi, 0.4, 500) };
            return Result(input).rules;
         };
         Assert::AreEqual(_T(""), rules(touching + 0.001).c_str());
         Assert::AreEqual(_T("PGS.Alignment.HorizontalCurveAdjusted "), rules(touching - 0.002).c_str()); // less than the input accuracy of 0.01 ft
         Assert::AreEqual(_T("PGS.Alignment.HorizontalCurveOverlap "), rules(touching - 0.1).c_str());
      }

      TEST_METHOD(CurveAfterAnAdjustedCurve_IsLocatedFromTheEndOfTheAdjustedCurve)
      {
         const Float64 T = Tangent(0.2, 500), L = 0.2 * 500;
         Input input;
         input.alignment.CompoundCurves = { Curve(1000, 0.2, 500), Curve(1000 + L - 0.002, 0.4, 500), Curve(1000 + 5 * L, 0.6, 500) };
         Result adjusted(input);

         // the second curve starts at the end of the first curve, so its end is a chord away
         const auto end = adjusted.CurveEnd(0);
         const Float64 chord = 2 * 500 * sin(0.1);
         const WBFL::Geometry::Point2d secondEnd(end.X() + chord * cos(0.3), end.Y() + chord * sin(0.3));

         // the PI of the third curve is on the tangent at the end of the second curve
         const Float64 distance = (1000 + 5 * L) - (1000 + L - 0.002 - T + L);
         const auto pi = adjusted.CurvePI(2);
         Assert::AreEqual(secondEnd.X() + distance * cos(0.4), pi.X(), 0.0001);
         Assert::AreEqual(secondEnd.Y() + distance * sin(0.4), pi.Y(), 0.0001);
      }

      TEST_METHOD(ProfileWithoutCurves_HasTheGradeOfTheInput)
      {
         Input input;
         input.profile = { 100.0, 50.0, 0.02 };
         Result result(input);
         Assert::AreEqual(52.0, result.profile->Elevation(200.0), 0.0001);
      }

      // a common input "mistake"
      TEST_METHOD(ProfileThatStartsAtThePVIOfItsFirstCurve_IsExtendedBack)
      {
         Input input;
         input.profile = { 1000.0, 50.0, 0.02, { { 1000.0, -0.02, 200.0, 0.0 } } };
         Result result(input);
         Assert::AreEqual(_T(""), result.rules.c_str());
         Assert::AreEqual(48.0, result.profile->Elevation(900.0), 0.0001); // start of the curve
         Assert::AreEqual(49.0, result.profile->Elevation(1000.0), 0.0001); // 50 - 0.04*200/8
      }

      TEST_METHOD(VerticalCurveProblems_AreReported)
      {
         auto rules = [](std::vector<VertCurveData> curves) {
            Input input;
            input.profile = { 0.0, 50.0, 0.02, curves };
            return Result(input).rules;
         };
         Assert::AreEqual(_T(""), rules({ { 1000, -0.02, 200, 0 }, { 1200, 0.02, 200, 0 } }).c_str());
         Assert::AreEqual(_T("PGS.Alignment.VerticalCurveOverlap "), rules({ { 1000, -0.02, 200, 0 }, { 1199, 0.02, 200, 0 } }).c_str());
         Assert::AreEqual(_T("PGS.Alignment.VerticalCurveOverlap "), rules({ { 50, -0.02, 200, 0 } }).c_str()); // starts before the profile
         Assert::AreEqual(_T("PGS.Alignment.VerticalCurveZeroLength "), rules({ { 1000, -0.02, 0, 0 } }).c_str());
         Assert::AreEqual(_T("PGS.Alignment.VerticalCurveSameGrades "), rules({ { 1000, 0.02, 200, 0 } }).c_str());
      }

      TEST_METHOD(SurfaceWithoutTemplates_IsLevelAndHasTheSameWidthAtBothEnds)
      {
         Result result(Input{});
         const auto& templates = result.surface->GetSurfaceTemplates();
         Assert::AreEqual((size_t)2, templates.size());
         for (IndexType segmentIdx = 0; segmentIdx < 2; segmentIdx++)
         {
            auto [width, slope, type] = templates[0]->GetSegmentParameters(segmentIdx);
            Assert::IsTrue(0 < width);
            for (const auto& surfaceTemplate : templates)
            {
               Assert::AreEqual(width, std::get<0>(surfaceTemplate->GetSegmentParameters(segmentIdx)));
               Assert::AreEqual(0.0, std::get<1>(surfaceTemplate->GetSegmentParameters(segmentIdx)));
            }
         }
      }

      TEST_METHOD(SlopesFromTheAlignmentPoint_ChangeSignOnItsLeftSide)
      {
         Input input;
         input.sections.NumberOfSegmentsPerSection = 4;
         input.sections.AlignmentPointIdx = 2;
         input.sections.ProfileGradePointIdx = 2;
         input.sections.RoadwaySectionTemplates = { { 0.0, -0.01, -0.04, { { 3.0, -0.02 }, { 4.0, -0.03 } } } };
         auto slopes = [&] {
            std::vector<Float64> slopes;
            Result result(input);
            const auto& templates = result.surface->GetSurfaceTemplates();
            Assert::AreEqual((size_t)2, templates.size()); // the only template is repeated at the other end
            for (IndexType segmentIdx = 0; segmentIdx < 4; segmentIdx++) slopes.push_back(std::get<1>(templates[1]->GetSegmentParameters(segmentIdx)));
            return slopes;
         };
         input.sections.slopeMeasure = RoadwaySectionData::RelativeToAlignmentPoint;
         Assert::IsTrue(slopes() == std::vector<Float64>{ 0.01, 0.02, -0.03, -0.04 });
         input.sections.slopeMeasure = RoadwaySectionData::FromLeftEdge;
         Assert::IsTrue(slopes() == std::vector<Float64>{ -0.01, -0.02, -0.03, -0.04 });
      }

      TEST_METHOD(Surface_CoversTheBridgeTheAlignmentAndTheProfile)
      {
         Input input;
         input.alignment.CompoundCurves = { Curve(5000, 0.2, 500) };
         input.sections.AlignmentPointIdx = input.sections.ProfileGradePointIdx = 1;
         input.sections.RoadwaySectionTemplates = { { 10.0, -0.02, -0.02 }, { 20.0, -0.02, -0.02 }, { 30.0, -0.02, -0.02 } };
         Result result(input);
         Assert::AreEqual((size_t)5, result.surface->GetSurfaceTemplates().size()); // the first and last are repeated at the ends
         const auto [start, end] = result.surface->GetStationRange();
         Assert::IsTrue(start.GetValue() <= Bridge().GetPier(0)->GetStation());
         Assert::IsTrue(5000 < end.GetValue());
      }

   private:
      struct Input
      {
         AlignmentData2 alignment;
         ProfileData2 profile;
         RoadwaySectionData sections;
      };

      struct Result
      {
         explicit Result(const Input& data) : input(data), builder(input.alignment, input.profile, input.sections, [this](auto, LPCTSTR rule, const auto&, LPCTSTR) { rules += std::_tstring(rule) + _T(" "); }),
            model(builder.CreateModel(Bridge())), alignment(model->CreateAlignment(RoadwayModelBuilder::AlignmentID)), profile(alignment->FindProfile(RoadwayModelBuilder::ProfileID)), surface(model->CreateSurface(RoadwayModelBuilder::SurfaceID))
         {
         }

         WBFL::Geometry::Point2d End() const { return alignment->GetPathElements().back()->GetEndPoint(); }
         WBFL::Geometry::Point2d CurveEnd(IndexType idx) const { return model->CreateCompoundCurve(builder.GetHorizontalCurveKeys().at(idx).second)->GetST(); }
         WBFL::Geometry::Point2d CurvePI(IndexType idx) const { return model->CreateCompoundCurve(builder.GetHorizontalCurveKeys().at(idx).second)->GetPI(); }

         Input input; // before the builder, which refers to it
         std::_tstring rules; // of the problems, each followed by a space
         RoadwayModelBuilder builder;
         std::shared_ptr<WBFL::COGO::Model> model;
         std::shared_ptr<WBFL::COGO::Alignment> alignment;
         std::shared_ptr<WBFL::COGO::Profile> profile;
         std::shared_ptr<WBFL::COGO::Surface> surface;
      };

      static std::_tstring RuleThatStopsTheAnalysis(const AlignmentData2& alignment)
      {
         ProfileData2 profile;
         RoadwaySectionData sections;
         std::_tstring rules;
         RoadwayModelBuilder builder(alignment, profile, sections, [&](auto, LPCTSTR rule, const auto&, LPCTSTR) { rules += rule; });
         Assert::ExpectException<PGS::XUnwind>([&] { builder.CreateModel(Bridge()); });
         return rules;
      }

      static CompoundCurveData Curve(Float64 pi, Float64 forwardBearing, Float64 radius) { return { pi, forwardBearing, radius, 0.0, 0.0, true }; }
      static Float64 Tangent(Float64 angle, Float64 radius) { return radius * tan(angle / 2); }

      static const CBridgeDescription2& Bridge()
      {
         static const auto bridge = [] {
            auto bridge = std::make_unique<CBridgeDescription2>();
            bridge->CreateFirstSpan(nullptr, nullptr, nullptr, INVALID_INDEX);
            CDeckPoint edges; // the width of the surface depends on the width of the deck
            edges.LeftEdge = edges.RightEdge = 5.0;
            bridge->GetDeckDescription()->SetDeckType(pgsTypes::sdtCompositeCIP);
            bridge->GetDeckDescription()->DeckEdgePoints = { edges };
            return bridge;
         }();
         return *bridge;
      }
   };
}
