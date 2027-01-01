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

// Tests of what the calculation agents do when they can't calculate: the exception, and that nothing half done is left.

#include "..\\WSDOTAgent\\StdAfx.h"
#include "CppUnitTest.h"
#include "ProjectSession.h"
#include <ReactionLocation.h>
#include <psgLib/LoadFactors.h>
#include <psgLib/PrestressLossCriteria.h>
#include <psgLib/SpecificationCriteria.h>
#include <psgLib/SpecLibraryEntry.h>
#include <IFace/AnalysisResults.h>
#include <IFace/Artifact.h>
#include <IFace/Bridge.h>
#include <IFace/Constructability.h>
#include <IFace/DistributionFactors.h>
#include <IFace/Intervals.h>
#include <IFace/PointOfInterest.h>
#include <IFace/PrestressForce.h>
#include <IFace/RatingSpecification.h>
#include <IFace/Project.h>
#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/PGSExceptions.h>
#include <LRFD/LiveLoadDistributionFactorBase.h>
#include <Units/Units.h>
#include <System/LogSinks.h>
#include <EAF/EAFStatusCenter.h>
#include <AgentTools.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <functional>
#include <System/Checks.h>
#include <tuple>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace PGSuperUnitTests;

namespace
{
   const CSegmentKey Segment(0, 1, 0);

   // The moment due to the slab at the middle of a girder. It needs the bridge model and the analysis.
   Float64 GetSlabMoment(const ProjectSession& session)
   {
      GET_IFACE2(session.GetBroker(), IIntervals, pIntervals);
      GET_IFACE2(session.GetBroker(), IPointOfInterest, pPoi);
      GET_IFACE2(session.GetBroker(), IProductForces, pForces);
      PoiList vPoi;
      pPoi->GetPointsOfInterest(Segment, POI_5L | POI_ERECTED_SEGMENT, &vPoi);
      Assert::IsFalse(vPoi.empty(), L"no point of interest at the middle of the segment");
      return pForces->GetMoment(pIntervals->GetLiveLoadInterval(), pgsTypes::pftSlab, vPoi.front(), pgsTypes::SimpleSpan, rtCumulative);
   }

   // A second group with a span and six girders after the group that has the temporary support, which then gets five
   void MakeGroupsWithFiveAndSixGirders(const ProjectSession& session)
   {
      GET_IFACE2(session.GetBroker(), IBridgeDescription, pBridge);
      pBridge->InsertSpan(pBridge->GetPierCount() - 1, pgsTypes::Ahead, 30, nullptr, nullptr, true, 1);
      pBridge->UseSameNumberOfGirdersInAllGroups(false);
      pBridge->SetGirderCount(GroupIndexType(0), 5);
      GET_IFACE2(session.GetBroker(), ILiveLoads, pLiveLoads);
      pLiveLoads->SetRangeOfApplicabilityAction(WBFL::LRFD::RangeOfApplicabilityAction::Ignore); // the girder spacing isn't what the test is about
   }

   // The points of interest at the supports and at the middle of a segment
   std::tuple<pgsPointOfInterest, pgsPointOfInterest, pgsPointOfInterest> GetStartMiddleAndEnd(const ProjectSession& session, PoiAttributeType attribute, const CSegmentKey& segmentKey = Segment)
   {
      GET_IFACE2(session.GetBroker(), IPointOfInterest, pPoi);
      std::vector<pgsPointOfInterest> result;
      for (const auto location : { POI_0L, POI_5L, POI_10L })
      {
         PoiList vPoi;
         pPoi->GetPointsOfInterest(segmentKey, location | attribute, &vPoi);
         Assert::AreEqual(size_t(1), vPoi.size());
         result.push_back(vPoi.front());
      }
      return { result[0], result[1], result[2] };
   }

   PGS::XUnwind::Reason GetReason(const std::function<void()>& f)
   {
      try
      {
         f();
      }
      catch (const PGS::XUnwind& e)
      {
         Assert::IsFalse(e.GetUserMessage().empty());
         Logger::WriteMessage(e.GetUserMessage().c_str());
         return e.GetReasonCode();
      }
      Assert::Fail(L"calculated with input that has errors");
      return PGS::XUnwind::Reason::Cancelled;
   }

   // Changes the input so that nothing can be calculated, asks twice, puts the input back, and calculates again
   void TestFailure(const std::function<void(const std::shared_ptr<WBFL::EAF::Broker>&)>& makeWrong, PGS::XUnwind::Reason reason)
   {
      ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
      const Float64 before = GetSlabMoment(session);
      Assert::AreNotEqual(0.0, before);

      makeWrong(session.GetBroker());
      auto& statusCenter = session.GetDocument().GetStatusCenter();
      IndexType nItems = 0;
      for (int i = 0; i < 2; i++) // the second time, nothing may be left of the first
      {
         Assert::IsTrue(reason == GetReason([&] { GetSlabMoment(session); }));
         Assert::IsTrue(WBFL::EAF::StatusSeverityType::Information != session.GetDocument().GetStatusCenter().GetSeverity(), L"the user can see why");
         if (i == 0) nItems = statusCenter.Count();
         Assert::AreEqual(nItems, statusCenter.Count(), L"the same problem is listed once");
      }

      session.GetTxnManager().Undo();
      Assert::AreEqual(before, GetSlabMoment(session), fabs(before) * 1e-9);
   }
}

namespace PGSuperUnitTests
{
   TEST_CLASS(CalculationAgentTests)
   {
   public:
      // The Bridge agent stops half way through its model
      TEST_METHOD(ASegmentWithoutLength_CantBeModeled)
      {
         TestFailure([](const auto& pBroker)
            {
               GET_IFACE2(pBroker, IBridgeDescription, pDescription);
               pDescription->SetConnectionGeometry(0, pgsTypes::Ahead, 200.0, ConnectionLibraryEntry::EndDistanceMeasurementType::FromPierAlongGirder, 200.0, ConnectionLibraryEntry::BearingOffsetMeasurementType::AlongGirder);
            }, PGS::XUnwind::Reason::ModelHasErrors);
      }

      // The bearings are beyond each other, although the segments have a length
      TEST_METHOD(BearingsBeyondEachOther_CantBeModeled)
      {
         TestFailure([](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetSpanLength(0, 1.0); }, PGS::XUnwind::Reason::ModelHasErrors);
      }

      // UHPC girders need the 9th Edition or later and one of the loss methods that go with it. One of the two isn't enough
      TEST_METHOD(UHPC_NeedsTheEditionAndTheLossMethod)
      {
         using Edition = WBFL::LRFD::BDSManager::Edition;
         using Method = PrestressLossCriteria::LossMethodType;
         const std::tuple<LPCTSTR, Edition, Method, bool> cases[] = {
            { _T("both"), Edition::NinthEdition2020, Method::AASHTO_REFINED, true },
            { _T("both, WSDOT"), Edition::NinthEdition2020, Method::WSDOT_REFINED, true },
            { _T("edition only"), Edition::NinthEdition2020, Method::AASHTO_LUMPSUM, false },
            { _T("method only"), Edition::EighthEdition2017, Method::AASHTO_REFINED, false },
            { _T("neither"), Edition::EighthEdition2017, Method::AASHTO_LUMPSUM, false } };

         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs", [&](psgLibraryManager& library)
            {
               auto& specs = *library.GetSpecLibrary();
               for (const auto& [name, edition, method, bOK] : cases)
               {
                  specs.NewEntry(name);
                  auto entry = *specs.LookupEntry(name);
                  auto specification = entry.GetSpecificationCriteria();
                  specification.bUseCurrentSpecification = false;
                  specification.Edition = edition;
                  entry.SetSpecificationCriteria(specification);
                  auto losses = entry.GetPrestressLossCriteria();
                  losses.LossMethod = method;
                  entry.SetPrestressLossCriteria(losses);
                  specs.UpdateEntry(entry, name);
               }
            });

         GET_IFACE2(session.GetBroker(), ISegmentData, pSegmentData);
         auto material = *pSegmentData->GetSegmentMaterial(Segment);
         material.Concrete.Type = pgsTypes::PCI_UHPC;
         material.Concrete.Fc = WBFL::Units::ConvertToSysUnits(18.0, WBFL::Units::Measure::KSI);
         pSegmentData->SetSegmentMaterial(Segment, material);

         GET_IFACE2(session.GetBroker(), ISpecification, pSpecification);
         GET_IFACE2(session.GetBroker(), IIntervals, pIntervals);
         GET_IFACE2(session.GetBroker(), ILosses, pLosses);
         for (const auto& [name, edition, method, bOK] : cases)
         {
            pSpecification->SetSpecification(name);
            const auto poi = std::get<1>(GetStartMiddleAndEnd(session, POI_RELEASED_SEGMENT));
            const auto calculate = [&] { pLosses->GetEffectivePrestressLoss(poi, pgsTypes::Permanent, pIntervals->GetIntervalCount() - 1, pgsTypes::End); };
            if (bOK) calculate();
            else Assert::IsTrue(PGS::XUnwind::Reason::ProjectCriteria == GetReason(calculate), name);
         }
      }

      // Exceptions of the coordinate geometry library
      TEST_METHOD(APierParallelToTheAlignment_CantBeModeled)
      {
         TestFailure([](const auto& pBroker)
            {
               GET_IFACE2(pBroker, IProjectEdit, pEdit);
               auto edit = pEdit->Edit(_T("parallel"));
               GET_IFACE2(pBroker, IRoadwayData, pRoadway);
               auto alignment = pRoadway->GetAlignmentData2();
               alignment.Direction = 0.0;
               pRoadway->SetAlignmentData2(alignment);
               GET_IFACE2(pBroker, IBridgeDescription, pDescription);
               pDescription->SetPierOrientation(1, _T("N 90 E"));
               edit.Commit();
            }, PGS::XUnwind::Reason::ModelHasErrors);
      }

      // A skew angle of 89 degrees is refused by the edit. A bearing can only be checked with the alignment.
      TEST_METHOD(ABearingAlmostParallelToTheAlignment_CantBeModeled)
      {
         TestFailure([](const auto& pBroker)
            {
               GET_IFACE2(pBroker, IProjectEdit, pEdit);
               auto edit = pEdit->Edit(_T("almost parallel"));
               GET_IFACE2(pBroker, IRoadwayData, pRoadway);
               auto alignment = pRoadway->GetAlignmentData2();
               alignment.Direction = 0.0;
               pRoadway->SetAlignmentData2(alignment);
               GET_IFACE2(pBroker, IBridgeDescription, pDescription);
               pDescription->SetPierOrientation(1, _T("N 89 E"));
               edit.Commit();
            }, PGS::XUnwind::Reason::ModelHasErrors);
      }

      TEST_METHOD(SpiralsLongerThanTheCurve_CantBeModeled)
      {
         TestFailure([](const auto& pBroker)
            {
               GET_IFACE2(pBroker, IRoadwayData, pRoadway);
               auto alignment = pRoadway->GetAlignmentData2();
               alignment.CompoundCurves.push_back({ 20.0, alignment.Direction + 0.1, 100.0, 400.0, 400.0, false });
               pRoadway->SetAlignmentData2(alignment);
            }, PGS::XUnwind::Reason::ModelHasErrors);
      }

      TEST_METHOD(VerticalCurvesInTheWrongOrder_CantBeModeled)
      {
         TestFailure([](const auto& pBroker)
            {
               GET_IFACE2(pBroker, IRoadwayData, pRoadway);
               auto profile = pRoadway->GetProfileData2();
               profile.VertCurves.push_back({ 200.0, 0.02, 30.0, 0.0 });
               profile.VertCurves.push_back({ 20.0, -0.02, 30.0, 0.0 });
               pRoadway->SetProfileData2(profile);
            }, PGS::XUnwind::Reason::ModelHasErrors);
      }

      // The Analysis agent stops half way through its model
      TEST_METHOD(ASlabOffsetLessThanTheSlab_CantBeAnalyzed)
      {
         TestFailure([](const auto& pBroker) { GET_IFACE2(pBroker, IBridgeDescription, p); p->SetSlabOffset(0.05); }, PGS::XUnwind::Reason::ModelHasErrors);
      }

      // The equations of the distribution factors are for spans up to 240 ft. The exception comes from the library, through Beams.
      TEST_METHOD(ASpanOutsideTheRangeOfTheDistributionFactors_NeedsARefinedAnalysis)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pDescription);
         GET_IFACE2(session.GetBroker(), ILiveLoads, pLiveLoads);
         GET_IFACE2(session.GetBroker(), ILiveLoadDistributionFactors, pFactors);
         pLiveLoads->SetRangeOfApplicabilityAction(WBFL::LRFD::RangeOfApplicabilityAction::Enforce);
         pFactors->TestRangeOfApplicability(CSpanKey(0, 1)); // the span of the model is in the range

         pDescription->SetSpanLength(0, WBFL::Units::ConvertToSysUnits(250.0, WBFL::Units::Measure::Feet));
         for (int i = 0; i < 2; i++) Assert::IsTrue(PGS::XUnwind::Reason::RefinedAnalysisRequired == GetReason([&] { pFactors->TestRangeOfApplicability(CSpanKey(0, 1)); }));
      }

      // A graph lists the vehicles in its controls, also when the bridge can't be analyzed
      TEST_METHOD(VehicleNames_DontNeedTheAnalysis)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IBridgeDescription, pDescription);
         GET_IFACE2(session.GetBroker(), ILiveLoads, pLiveLoads);
         GET_IFACE2(session.GetBroker(), ILiveLoadDistributionFactors, pFactors);
         GET_IFACE2(session.GetBroker(), IProductLoads, pProductLoads);
         const auto design = pProductLoads->GetVehicleNames(pgsTypes::lltDesign, Segment);
         const auto fatigue = pProductLoads->GetVehicleNames(pgsTypes::lltFatigue, Segment);
         Assert::IsFalse(design.empty());

         pLiveLoads->SetRangeOfApplicabilityAction(WBFL::LRFD::RangeOfApplicabilityAction::Enforce);
         pDescription->SetSpanLength(0, WBFL::Units::ConvertToSysUnits(250.0, WBFL::Units::Measure::Feet));
         Assert::IsTrue(PGS::XUnwind::Reason::RefinedAnalysisRequired == GetReason([&] { pFactors->TestRangeOfApplicability(CSpanKey(0, 1)); }));
         Assert::IsTrue(design == pProductLoads->GetVehicleNames(pgsTypes::lltDesign, Segment));
         Assert::IsTrue(fatigue == pProductLoads->GetVehicleNames(pgsTypes::lltFatigue, Segment));
      }

      // The designer's decisions are in the application's log, and its own file has all of its lines
      TEST_METHOD(ADesign_IsInTheLogAndInTheFileOfItsProject)
      {
         const auto file = std::filesystem::temp_directory_path() / (L"DesignLog" + std::to_wstring(::GetCurrentProcessId()) + L".log");
         ::SetEnvironmentVariable(L"PGS_DESIGN_LOG", L"1");
         ::SetEnvironmentVariable(L"PGS_DESIGN_LOG_FILE", file.c_str());
         ::SetEnvironmentVariable(L"PGS_DESIGN_LOG_DETAIL", nullptr);
         const auto pLog = std::make_shared<WBFL::System::CaptureLogSink>();
         pLog->SetLevel(WBFL::System::LogSeverity::Info);
         pLog->SetCategoryFilter(L"PGS.Designer");
         WBFL::System::Logger::AddSink(pLog);
         {
            ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
            GET_IFACE2(session.GetBroker(), IArtifact, pArtifacts);
            pArtifacts->CreateDesignArtifact(Segment, true, sodDefault, cdDesignForMinStrength, sdtNoDesign);
         }
         WBFL::System::Logger::RemoveSink(pLog);
         ::SetEnvironmentVariable(L"PGS_DESIGN_LOG", nullptr);
         ::SetEnvironmentVariable(L"PGS_DESIGN_LOG_FILE", nullptr);

         std::ifstream stream(file, std::ios::binary);
         const std::string text((std::istreambuf_iterator<char>(stream)), std::istreambuf_iterator<char>());
         stream.close();
         std::filesystem::remove(file);
         Assert::AreEqual(size_t(0), text.find("Log opened "));
         Assert::IsTrue(text.find("DESIGN SUMMARY") != std::string::npos);
         Assert::IsTrue(text.find("[i00] |  ") != std::string::npos || text.find("[i01] |  ") != std::string::npos, L"iterations and indented scopes");
         Assert::IsTrue(text.find("Log closed ") != std::string::npos);

         const auto records = pLog->GetRecords();
         Assert::IsFalse(records.empty());
         for (const auto& record : records)
         {
            Assert::IsTrue(record.Severity == WBFL::System::LogSeverity::Info, record.GetMessage().c_str()); // DLOG is Debug
            Assert::IsTrue(record.GetMessage().find(L"[") != std::wstring::npos);
            Assert::IsTrue(text.find(WBFL::System::ToUtf8(record.GetMessage())) != std::string::npos, L"the file has the line too");
         }
         Assert::IsTrue(std::any_of(records.begin(), records.end(), [](const auto& record) { return !record.GetScopes().empty(); }), L"the steps of the design are the scopes");
      }

      TEST_METHOD(LocationsOfPiersAndTemporarySupports)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         MakeGroupsWithFiveAndSixGirders(session);
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         Assert::AreEqual(GirderIndexType(5), pBridge->GetGirderCount(0));
         Assert::AreEqual(GirderIndexType(6), pBridge->GetGirderCount(1));
         constexpr Float64 tolerance = 0.0001;

         // Before the start of a segment the location is negative, for a pier and for a temporary support in a closure joint
         const CSegmentKey left(0, 0, 0), right(0, 0, 1), next(1, 0, 0);
         Assert::AreEqual(-0.3048, pBridge->GetPierLocationInSegment(0, left).value(), tolerance);
         Assert::AreEqual(45.4152, pBridge->GetPierLocationInSegment(1, left).value(), tolerance);
         Assert::AreEqual(53.0352, pBridge->GetTemporarySupportLocationInSegment(0, left).value(), tolerance);
         Assert::AreEqual(-0.1524, pBridge->GetTemporarySupportLocationInSegment(0, right).value(), tolerance);

         // Empty if it isn't on the segment
         Assert::IsFalse(pBridge->GetPierLocationInSegment(2, left).has_value());
         Assert::IsFalse(pBridge->GetPierLocationInSegment(1, right).has_value());
         Assert::IsFalse(pBridge->GetTemporarySupportLocationInSegment(0, next).has_value());

         // On the girder, in path coordinates: they start at the first pier
         Assert::AreEqual(0.0, pBridge->GetPierLocationInGirder(0, left), tolerance);
         Assert::AreEqual(45.72, pBridge->GetPierLocationInGirder(1, left), tolerance);
         Assert::AreEqual(53.34, pBridge->GetTemporarySupportLocationInGirder(0, left).value(), tolerance);
         const auto [spanIdx, Xspan] = pBridge->GetTemporarySupportLocationInSpan(0, left).value();
         Assert::AreEqual(SpanIndexType(1), spanIdx);
         Assert::AreEqual(7.62, Xspan, tolerance);

         // Empty for a girder of another group, and for a girder that the group of the temporary support doesn't have
         for (const auto& girderKey : { CGirderKey(1, 0), CGirderKey(1, 5), CGirderKey(0, 5) })
         {
            Assert::IsFalse(pBridge->GetTemporarySupportLocationInGirder(0, girderKey).has_value());
            Assert::IsFalse(pBridge->GetTemporarySupportLocationInSpan(0, girderKey).has_value());
         }

         Assert::ExpectException<WBFL::System::XProgrammingError>([&] { pBridge->GetPierLocationInGirder(0, CGirderKey(1, 0)); });
      }

      // The first group has five girders, so its last girder is in the fifth and the sixth line
      TEST_METHOD(GirdersOfAGirderLine)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         MakeGroupsWithFiveAndSixGirders(session);
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         Assert::AreEqual(GirderIndexType(6), pBridge->GetGirderlineCount());
         for (GirderIndexType lineIdx = 0; lineIdx < 6; lineIdx++)
         {
            const std::vector<CGirderKey> expected{ CGirderKey(0, lineIdx == 5 ? 4 : lineIdx), CGirderKey(1, lineIdx) };
            std::vector<CGirderKey> vGirderKeys;
            pBridge->GetGirderline(lineIdx, &vGirderKeys);
            Assert::IsTrue(expected == vGirderKeys);

            Float64 length = 0;
            for (const auto& girderKey : expected)
            {
               Assert::IsTrue(girderKey == pBridge->GetGirderInLine(lineIdx, girderKey.groupIndex));
               SpanIndexType startSpanIdx, endSpanIdx;
               pBridge->GetGirderGroupSpans(girderKey.groupIndex, &startSpanIdx, &endSpanIdx);
               for (SpanIndexType spanIdx = startSpanIdx; spanIdx <= endSpanIdx; spanIdx++)
                  Assert::IsTrue(CSpanKey(spanIdx, girderKey.girderIndex) == pBridge->GetSpanInLine(lineIdx, spanIdx));
               length += pBridge->GetGirderLength(girderKey);
            }
            Assert::AreEqual(length, pBridge->GetGirderlineLength(lineIdx), 0.0001);
         }
      }

      // The model is for a girder line. The sixth line has the last girder of the group with five, so two lines share a girder. That ended the
      // program. The time-step analysis can't do it, and says so. The lines that every group has are analyzed.
      TEST_METHOD(GroupsWithDifferentNumbersOfGirders_AreAnalyzedOrRefused)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         MakeGroupsWithFiveAndSixGirders(session);
         GET_IFACE2(session.GetBroker(), IIntervals, pIntervals);
         GET_IFACE2(session.GetBroker(), IPointOfInterest, pPoi);
         GET_IFACE2(session.GetBroker(), IProductForces, pForces);
         const auto GetMoment = [&](GirderIndexType gdrIdx)
         {
            PoiList vPoi;
            pPoi->GetPointsOfInterest(CSpanKey(2, gdrIdx), POI_5L | POI_SPAN, &vPoi);
            return pForces->GetMoment(pIntervals->GetLiveLoadInterval(), pgsTypes::pftGirder, vPoi.front(), pgsTypes::ContinuousSpan, rtCumulative);
         };
         const Float64 first = GetMoment(0);
         Assert::IsTrue(0 < first);
         Assert::IsTrue(PGS::XUnwind::Reason::ModelHasErrors == GetReason([&] { GetMoment(5); }));
         Assert::AreEqual(first, GetMoment(4), 0.001 * first); // also after the sixth line was refused
      }

      TEST_METHOD(AnOrientation_IsConvertedToASkewAngle)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         Assert::AreEqual(0.0, pBridge->GetSkewAngle(0, _T("Normal")).value());
         const Float64 left = pBridge->GetSkewAngle(0, _T("10 0 0.0 L")).value();
         Assert::AreEqual(WBFL::Units::ConvertToSysUnits(10.0, WBFL::Units::Measure::Degree), fabs(left), 0.000001);
         Assert::AreEqual(-left, pBridge->GetSkewAngle(0, _T("10 0 0.0 R")).value(), 0.000001);
         Assert::IsTrue(pBridge->GetSkewAngle(0, _T("N 10 0 0.0 E")).has_value());
         for (const auto* text : { _T(""), _T("abc"), _T("N 10 0 0.0") })
         {
            Assert::IsFalse(pBridge->GetSkewAngle(0, text).has_value(), text);
         }
      }

      TEST_METHOD(AnOrientationThatCantBeRead_IsReported)
      {
         ChangedModel model(L"SimpleSpan.pgs", "<Orientation>[^<]*", "<Orientation>abc");
         ProjectSession session(model.GetPath());
         Assert::IsTrue(PGS::XUnwind::Reason::ModelHasErrors == GetReason([&] { GetSlabMoment(session); }));
      }

      // Loads of outside clients (IExternalLoading), compared with the equations of a simple span
      TEST_METHOD(ExternalLoads_AreInTheResults)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IExternalLoading, pLoading);
         GET_IFACE2(session.GetBroker(), IIntervals, pIntervals);
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         const auto [start, middle, end] = GetStartMiddleAndEnd(session, POI_ERECTED_SEGMENT);
         const Float64 L = pBridge->GetSpanLength(CSpanKey(0, Segment.girderIndex));
         const IntervalIndexType intervalIdx = pIntervals->GetLiveLoadInterval();
         const Float64 P = 100000, w = 10000; // N, N/m

         pLoading->CreateLoading(Segment.girderIndex, _T("Point"));
         pLoading->CreateConcentratedLoad(intervalIdx, _T("Point"), middle, 0, -P, 0);
         Assert::AreEqual(P * L / 4, pLoading->GetMoment(intervalIdx, _T("Point"), middle, pgsTypes::SimpleSpan, rtCumulative), 0.001 * P * L / 4);

         pLoading->CreateLoading(Segment.girderIndex, _T("Uniform"));
         pLoading->CreateUniformLoad(intervalIdx, _T("Uniform"), start, end, 0, -w);
         Assert::AreEqual(w * L * L / 8, pLoading->GetMoment(intervalIdx, _T("Uniform"), middle, pgsTypes::SimpleSpan, rtCumulative), 0.001 * w * L * L / 8);

         // A loading that exists already keeps its loads
         pLoading->CreateLoading(Segment.girderIndex, _T("Point"));
         Assert::AreEqual(P * L / 4, pLoading->GetMoment(intervalIdx, _T("Point"), middle, pgsTypes::SimpleSpan, rtCumulative), 0.001 * P * L / 4);

         // Before erection, the loads are in the model of the segment
         const auto [releaseStart, releaseMiddle, releaseEnd] = GetStartMiddleAndEnd(session, POI_RELEASED_SEGMENT);
         const IntervalIndexType releaseIdx = pIntervals->GetPrestressReleaseInterval(Segment);
         Float64 left, right;
         pLoading->CreateConcentratedLoad(releaseIdx, _T("Point"), releaseMiddle, 0, -P, 0);
         pLoading->GetSegmentReactions(Segment, releaseIdx, _T("Point"), pgsTypes::SimpleSpan, rtCumulative, &left, &right);
         Assert::AreEqual(P, left + right, 0.001 * P);
         const Float64 W = w * (releaseEnd.GetDistFromStart() - releaseStart.GetDistFromStart());
         pLoading->CreateUniformLoad(releaseIdx, _T("Uniform"), releaseStart, releaseEnd, 0, -w);
         pLoading->GetSegmentReactions(Segment, releaseIdx, _T("Uniform"), pgsTypes::SimpleSpan, rtCumulative, &left, &right);
         Assert::AreEqual(W, left + right, 0.001 * W);
      }

      // The reactions of the load combinations CR, SH and RE are those of the one product load that they consist of
      TEST_METHOD(ReactionsOfTimeDependentCombinations_AreThoseOfTheirProductLoads)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), IReactions, pReactions);
         GET_IFACE2(session.GetBroker(), IIntervals, pIntervals);
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         const CGirderKey girderKey(0, 0);
         const IntervalIndexType lastIntervalIdx = pIntervals->GetIntervalCount() - 1;
         const std::pair<LoadingCombinationType, pgsTypes::ProductForceType> cases[]{ {lcCR, pgsTypes::pftCreep}, {lcSH, pgsTypes::pftShrinkage}, {lcRE, pgsTypes::pftRelaxation} };
         Float64 largest = 0;
         for (const auto& [combo, pfType] : cases)
         {
            for (PierIndexType pierIdx = 0; pierIdx < pBridge->GetPierCount(); pierIdx++)
            {
               for (const auto resultsType : { rtIncremental, rtCumulative })
               {
                  const auto product = pReactions->GetReaction(girderKey, pierIdx, pgsTypes::stPier, lastIntervalIdx, pfType, pgsTypes::ContinuousSpan, resultsType);
                  const auto combined = pReactions->GetReaction(girderKey, pierIdx, pgsTypes::stPier, lastIntervalIdx, combo, pgsTypes::ContinuousSpan, resultsType);
                  const auto text = std::to_wstring(combo) + L", pier " + std::to_wstring(pierIdx) + L", " + std::to_wstring(resultsType) + L": product " + std::to_wstring(product.Fy) + L", combination " + std::to_wstring(combined.Fy);
                  Logger::WriteMessage(text.c_str());
                  Assert::AreEqual(product.Fy, combined.Fy, 0.001, text.c_str());
                  Assert::AreEqual(product.Mz, combined.Mz, 0.001, text.c_str());
                  if (resultsType == rtCumulative) largest = (std::max)(largest, fabs(product.Fy));
               }
            }
         }
         Assert::IsTrue(1.0 < largest, L"the test needs restraint reactions"); // N
      }

      // Creep, shrinkage and relaxation don't put a load on the bridge, so their reactions add up to zero, before and after a temporary
      // support is removed. The removal puts the reaction of the support back on the girder.
      TEST_METHOD(ReactionsOfTimeDependentEffects_AddUpToZero_AlsoAfterATemporarySupportIsRemoved)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), IReactions, pReactions);
         GET_IFACE2(session.GetBroker(), IBearingDesign, pBearings);
         GET_IFACE2(session.GetBroker(), IIntervals, pIntervals);
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         const CGirderKey girderKey(0, 0);
         const auto bat = pgsTypes::ContinuousSpan;
         const PierIndexType nPiers = pBridge->GetPierCount();
         const SupportIndexType nTowers = pBridge->GetTemporarySupportCount();
         Assert::IsTrue(0 < nTowers, L"the test needs a temporary support");
         const IntervalIndexType lastIntervalIdx = pIntervals->GetIntervalCount() - 1;
         Float64 largestAtTower = 0;
         for (const auto combo : { lcCR, lcSH, lcRE })
         {
            std::vector<Float64> previous(nPiers, 0.0);
            for (IntervalIndexType intervalIdx = pIntervals->GetFirstSegmentErectionInterval(girderKey); intervalIdx <= lastIntervalIdx; intervalIdx++)
            {
               const auto text = L"combination " + std::to_wstring(combo) + L", interval " + std::to_wstring(intervalIdx);
               Float64 sum = 0;
               for (PierIndexType pierIdx = 0; pierIdx < nPiers; pierIdx++)
               {
                  const Float64 R = pReactions->GetReaction(girderKey, pierIdx, pgsTypes::stPier, intervalIdx, combo, bat, rtCumulative).Fy;
                  const Float64 dR = pReactions->GetReaction(girderKey, pierIdx, pgsTypes::stPier, intervalIdx, combo, bat, rtIncremental).Fy;
                  Assert::AreEqual(R - previous[pierIdx], dR, 1.0, text.c_str()); // N
                  previous[pierIdx] = R;
                  sum += R;

                  ReactionLocation location;
                  location.PierIdx = pierIdx;
                  location.GirderKey = girderKey;
                  location.Face = pierIdx == 0 ? rftAhead : (pierIdx == nPiers - 1 ? rftBack : rftMid);
                  Assert::AreEqual(R, pBearings->GetBearingCombinedReaction(intervalIdx, location, combo, bat, rtCumulative), 1.0, text.c_str());
               }
               for (SupportIndexType tsIdx = 0; tsIdx < nTowers; tsIdx++)
               {
                  // the cumulative reaction of a removed support stays what it was at its removal, it doesn't hold the girder any more
                  if (pIntervals->GetTemporarySupportRemovalInterval(tsIdx) <= intervalIdx) continue;

                  const Float64 R = pReactions->GetReaction(girderKey, tsIdx, pgsTypes::stTemporary, intervalIdx, combo, bat, rtCumulative).Fy;
                  largestAtTower = (std::max)(largestAtTower, fabs(R));
                  sum += R;
               }
               Assert::AreEqual(0.0, sum, 10.0, text.c_str());
            }
         }
         Assert::IsTrue(100.0 < largestAtTower, L"the test needs a reaction at the temporary support"); // N
      }

      // Creep, shrinkage and relaxation only load the girder with reactions. So the shear is the sum of the reactions to the left, and the
      // moment changes with the shear. That stays so after a temporary support is removed. The time-step losses use the same moments.
      TEST_METHOD(ForcesOfTimeDependentEffects_MatchTheReactions_AlsoAfterATemporarySupportIsRemoved)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), IReactions, pReactions);
         GET_IFACE2(session.GetBroker(), IIntervals, pIntervals);
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         GET_IFACE2(session.GetBroker(), IPointOfInterest, pPoi);
         GET_IFACE2(session.GetBroker(), IProductForces2, pForces);
         GET_IFACE2(session.GetBroker(), ICombinedForces2, pCombined);
         GET_IFACE2(session.GetBroker(), ILosses, pLosses);
         const CGirderKey girderKey(0, 0);
         const auto bat = pgsTypes::ContinuousSpan;
         const PierIndexType nPiers = pBridge->GetPierCount();
         const IntervalIndexType removalIntervalIdx = pIntervals->GetTemporarySupportRemovalInterval(0);
         const IntervalIndexType lastIntervalIdx = pIntervals->GetIntervalCount() - 1;
         Float64 largestRemovalMoment = 0;
         for (int i = 0; i < 3; i++)
         {
            const auto pfType = (pgsTypes::ProductForceType)(pgsTypes::pftCreep + i);
            const auto combo = (LoadingCombinationType)(lcCR + i);
            for (SegmentIndexType segIdx = 0; segIdx < pBridge->GetSegmentCount(girderKey); segIdx++)
            {
               PoiList vPoi;
               pPoi->GetPointsOfInterest(CSegmentKey(girderKey, segIdx), POI_ERECTED_SEGMENT | POI_TENTH_POINTS, &vPoi);
               auto M0 = pForces->GetMoment(removalIntervalIdx - 1, pfType, vPoi, bat, rtCumulative);
               auto V0 = pForces->GetShear(removalIntervalIdx - 1, pfType, vPoi, bat, rtCumulative);
               auto D0 = pForces->GetDeflection(removalIntervalIdx - 1, pfType, vPoi, bat, rtCumulative);
               auto R0 = pForces->GetRotation(removalIntervalIdx - 1, pfType, vPoi, bat, rtCumulative);
               for (IntervalIndexType intervalIdx = removalIntervalIdx; intervalIdx <= lastIntervalIdx; intervalIdx++)
               {
                  const auto M = pForces->GetMoment(intervalIdx, pfType, vPoi, bat, rtCumulative);
                  const auto V = pForces->GetShear(intervalIdx, pfType, vPoi, bat, rtCumulative);
                  const auto D = pForces->GetDeflection(intervalIdx, pfType, vPoi, bat, rtCumulative);
                  const auto R = pForces->GetRotation(intervalIdx, pfType, vPoi, bat, rtCumulative);
                  const auto dM = pForces->GetMoment(intervalIdx, pfType, vPoi, bat, rtIncremental);
                  const auto dV = pForces->GetShear(intervalIdx, pfType, vPoi, bat, rtIncremental);
                  const auto dD = pForces->GetDeflection(intervalIdx, pfType, vPoi, bat, rtIncremental);
                  const auto dR = pForces->GetRotation(intervalIdx, pfType, vPoi, bat, rtIncremental);
                  const auto Mcombo = pCombined->GetMoment(intervalIdx, combo, vPoi, bat, rtCumulative);
                  for (size_t j = 0; j < vPoi.size(); j++)
                  {
                     const auto text = std::format(L"load {}, interval {}, segment {}, point {}", i, intervalIdx, segIdx, j);
                     Assert::AreEqual(M[j] - M0[j], dM[j], 1.0, (L"moment " + text).c_str()); // N-m
                     Assert::AreEqual(V[j].Left() - V0[j].Left(), dV[j].Left(), 1.0, (L"shear " + text).c_str()); // N
                     Assert::AreEqual(D[j] - D0[j], dD[j], 1.0e-6, (L"deflection " + text).c_str()); // m
                     Assert::AreEqual(R[j] - R0[j], dR[j], 1.0e-7, (L"rotation " + text).c_str());
                     Assert::AreEqual(M[j], Mcombo[j], 1.0, (L"combination " + text).c_str());
                     if (intervalIdx == removalIntervalIdx) largestRemovalMoment = (std::max)(largestRemovalMoment, fabs(dM[j]));

                     const auto& details = pLosses->GetLossDetails(vPoi[j], intervalIdx)->TimeStepDetails[intervalIdx];
                     Assert::AreEqual(M[j], details.Mi[pfType], 1.0, (L"moment in the losses " + text).c_str());
                     Assert::AreEqual(V[j].Left(), details.Vi[pfType], 1.0, (L"shear in the losses " + text).c_str());

                     // statics, away from the piers
                     const Float64 X = pPoi->ConvertPoiToGirderCoordinate(vPoi[j]);
                     Float64 sum = 0;
                     bool bNearPier = false;
                     for (PierIndexType pierIdx = 0; pierIdx < nPiers; pierIdx++)
                     {
                        const Float64 Xpier = pBridge->GetPierLocationInGirder(pierIdx, girderKey);
                        if (fabs(X - Xpier) < 1.5) bNearPier = true;
                        if (Xpier < X) sum += pReactions->GetReaction(girderKey, pierIdx, pgsTypes::stPier, intervalIdx, combo, bat, rtCumulative).Fy;
                     }
                     if (!bNearPier) Assert::AreEqual(fabs(sum), fabs(V[j].Left()), 10.0, (L"statics, shear " + text).c_str());

                     if (0 < j && IsEqual(V[j - 1].Right(), V[j].Left(), 1.0))
                     {
                        const Float64 dX = X - pPoi->ConvertPoiToGirderCoordinate(vPoi[j - 1]);
                        Assert::AreEqual(fabs(V[j].Left() * dX), fabs(M[j] - M[j - 1]), 100.0, (L"statics, moment " + text).c_str());
                     }
                  }
                  M0 = M; V0 = V; D0 = D; R0 = R;
               }
            }
         }
         Assert::IsTrue(1000.0 < largestRemovalMoment, L"the removal of the temporary support must change the moments"); // N-m
      }

      // These changes make new analysis models. The time-step analysis must add its loads to them again.
      TEST_METHOD(TimeDependentEffects_AreStillThere_AfterTheLoadModifiersOrTheRatingOptionsChange)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), IReactions, pReactions);
         GET_IFACE2(session.GetBroker(), IProductForces, pForces);
         GET_IFACE2(session.GetBroker(), IPointOfInterest, pPoi);
         GET_IFACE2(session.GetBroker(), ILoadModifiers, pLoadModifiers);
         GET_IFACE2(session.GetBroker(), IRatingSpecification, pRatingSpec);
         GET_IFACE2(session.GetBroker(), IIntervals, pIntervals);
         const IntervalIndexType intervalIdx = pIntervals->GetIntervalCount() - 1;
         PoiList vPoi;
         pPoi->GetPointsOfInterest(CSegmentKey(0, 0, 0), POI_5L | POI_ERECTED_SEGMENT, &vPoi);
         const auto getReaction = [&] { return pReactions->GetReaction(CGirderKey(0, 0), 1, pgsTypes::stPier, intervalIdx, lcCR, pgsTypes::ContinuousSpan, rtCumulative).Fy; };
         const auto getMoment = [&] { return pForces->GetMoment(intervalIdx, pgsTypes::pftCreep, vPoi.front(), pgsTypes::ContinuousSpan, rtCumulative); };
         const Float64 R = getReaction();
         const Float64 M = getMoment();
         Assert::IsTrue(1000.0 < fabs(R) && 1000.0 < fabs(M), L"the test needs creep effects");

         pLoadModifiers->SetRedundancyFactor(ILoadModifiers::Level::High, 1.05);
         Assert::AreEqual(M, getMoment(), 1.0, L"moment, load modifiers");
         Assert::AreEqual(R, getReaction(), 1.0, L"reaction, load modifiers");

         pRatingSpec->SetCreepFactor(pgsTypes::StrengthI_Inventory, pRatingSpec->GetCreepFactor(pgsTypes::StrengthI_Inventory) + 0.5);
         Assert::AreEqual(M, getMoment(), 1.0, L"moment, rating options");
         Assert::AreEqual(R, getReaction(), 1.0, L"reaction, rating options");
      }

      // The load modifiers of LRFD Eq. 3.4.1-1 apply to all loads of a strength limit state, including creep, shrinkage and relaxation.
      // A load that adds to the extreme value is multiplied by the modifier, a load that reduces it is divided by it (LRFD 1.3.2.1).
      // The modifier is 1.0 for the other limit states.
      static void CheckLimitStateCombinations(ProjectSession& session)
      {
         GET_IFACE2(session.GetBroker(), IBearingDesign, pBearings);
         GET_IFACE2(session.GetBroker(), ILimitStateForces, pLimitStates);
         GET_IFACE2(session.GetBroker(), ILimitStateForces2, pLimitStates2);
         GET_IFACE2(session.GetBroker(), ICombinedForces2, pCombined);
         GET_IFACE2(session.GetBroker(), IReactions, pReactions);
         GET_IFACE2(session.GetBroker(), ILoadFactors, pLoadFactors);
         GET_IFACE2(session.GetBroker(), ILoadModifiers, pLoadModifiers);
         GET_IFACE2(session.GetBroker(), IIntervals, pIntervals);
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         GET_IFACE2(session.GetBroker(), IPointOfInterest, pPoi);
         const CGirderKey girderKey(0, 0);
         const auto bat = pgsTypes::ContinuousSpan;
         const IntervalIndexType intervalIdx = pIntervals->GetLiveLoadInterval() - 1; // no live load yet
         const IntervalIndexType lastIntervalIdx = pIntervals->GetIntervalCount() - 1;
         const PierIndexType nPiers = pBridge->GetPierCount();
         const CLoadFactors* pFactors = pLoadFactors->GetLoadFactors();
         const Float64 modifier = pLoadModifiers->GetDuctilityFactor() * pLoadModifiers->GetRedundancyFactor() * pLoadModifiers->GetImportanceFactor();

         PoiList vPoi;
         for (SegmentIndexType segIdx = 0; segIdx < pBridge->GetSegmentCount(girderKey); segIdx++)
         {
            PoiList vSegPoi;
            pPoi->GetPointsOfInterest(CSegmentKey(girderKey, segIdx), POI_5L | POI_ERECTED_SEGMENT, &vSegPoi);
            vPoi.insert(vPoi.end(), vSegPoi.begin(), vSegPoi.end());
         }

         for (const auto limitState : { pgsTypes::ServiceI, pgsTypes::StrengthI })
         {
            const bool bStrength = (limitState == pgsTypes::StrengthI);
            const Float64 etaMax = (bStrength ? max(modifier, 0.95) : 1.0);    // LRFD Eq. 1.3.2.1-2
            const Float64 etaMin = (bStrength ? min(1 / modifier, 1.0) : 1.0); // LRFD Eq. 1.3.2.1-3

            struct Factors { LoadingCombinationType Combo; Float64 Min, Max; };
            std::vector<Factors> factors{ {lcDC}, {lcDW}, {lcCR}, {lcSH}, {lcRE}, {lcPS} };
            pFactors->GetDC(limitState, &factors[0].Min, &factors[0].Max);
            pFactors->GetDW(limitState, &factors[1].Min, &factors[1].Max);
            pFactors->GetCR(limitState, &factors[2].Min, &factors[2].Max);
            pFactors->GetSH(limitState, &factors[3].Min, &factors[3].Max);
            pFactors->GetRE(limitState, &factors[4].Min, &factors[4].Max);
            pFactors->GetPS(limitState, &factors[5].Min, &factors[5].Max);

            // A load that reduces the extreme value has the minimum load factor (LRFD 3.4.1)
            bool bReduces = false;
            const auto check = [&](const wchar_t* what, size_t i, const auto& getEffect, Float64 min, Float64 max, Float64 LLmin = 0, Float64 LLmax = 0)
            {
               // live load has the maximum load modifier in both extreme values
               Float64 expectedMin = etaMax * pFactors->GetLLIMMin(limitState) * LLmin;
               Float64 expectedMax = etaMax * pFactors->GetLLIMMax(limitState) * LLmax;
               for (const auto& f : factors)
               {
                  const Float64 value = getEffect(f.Combo);
                  expectedMax += value * (0 <= value ? f.Max * etaMax : f.Min * etaMin);
                  expectedMin += value * (value <= 0 ? f.Max * etaMax : f.Min * etaMin);
                  bReduces |= (f.Combo == lcCR && value < -1000.0);
               }
               const auto text = std::format(L"{} {}, limit state {}", what, i, (int)limitState);
               Assert::AreEqual(expectedMin, min, 10.0, (L"minimum " + text).c_str()); // N, N-m
               Assert::AreEqual(expectedMax, max, 10.0, (L"maximum " + text).c_str());
            };

            std::vector<Float64> Mmin, Mmax;
            std::vector<WBFL::System::SectionValue> Vmin, Vmax;
            pLimitStates2->GetMoment(intervalIdx, limitState, vPoi, bat, &Mmin, &Mmax);
            pLimitStates2->GetShear(intervalIdx, limitState, vPoi, bat, &Vmin, &Vmax);
            std::map<LoadingCombinationType, std::vector<Float64>> M;
            std::map<LoadingCombinationType, std::vector<WBFL::System::SectionValue>> V;
            for (const auto& f : factors)
            {
               M[f.Combo] = pCombined->GetMoment(intervalIdx, f.Combo, vPoi, bat, rtCumulative);
               V[f.Combo] = pCombined->GetShear(intervalIdx, f.Combo, vPoi, bat, rtCumulative);
            }
            for (size_t i = 0; i < vPoi.size(); i++)
            {
               check(L"moment", i, [&](auto combo) { return M[combo][i]; }, Mmin[i], Mmax[i]);
               check(L"shear", i, [&](auto combo) { return V[combo][i].Left(); }, Vmin[i].Left(), Vmax[i].Left());
            }

            // with live load
            std::vector<Float64> LLmin, LLmax;
            pLimitStates2->GetMoment(lastIntervalIdx, limitState, vPoi, bat, &Mmin, &Mmax);
            pCombined->GetCombinedLiveLoadMoment(lastIntervalIdx, pgsTypes::lltDesign, vPoi, bat, &LLmin, &LLmax);
            for (const auto& f : factors)
            {
               M[f.Combo] = pCombined->GetMoment(lastIntervalIdx, f.Combo, vPoi, bat, rtCumulative);
            }
            for (size_t i = 0; i < vPoi.size(); i++)
            {
               check(L"moment with live load", i, [&](auto combo) { return M[combo][i]; }, Mmin[i], Mmax[i], LLmin[i], LLmax[i]);
            }

            for (PierIndexType pierIdx = 0; pierIdx < nPiers; pierIdx++)
            {
               const auto getReaction = [&](auto combo) { return pReactions->GetReaction(girderKey, pierIdx, pgsTypes::stPier, intervalIdx, combo, bat, rtCumulative).Fy; };
               Float64 min, max;
               pLimitStates->GetLSReaction(intervalIdx, limitState, pierIdx, girderKey, bat, true, &min, &max);
               check(L"pier", pierIdx, getReaction, min, max);

               ReactionLocation location;
               location.PierIdx = pierIdx;
               location.GirderKey = girderKey;
               location.Face = pierIdx == 0 ? rftAhead : (pierIdx == nPiers - 1 ? rftBack : rftMid);
               pBearings->GetBearingLimitStateReaction(intervalIdx, location, limitState, bat, true, &min, &max);
               check(L"bearing", pierIdx, getReaction, min, max);
            }
            Assert::IsTrue(bReduces, L"the test needs creep effects that reduce the maximum");
         }
      }

      TEST_METHOD(LoadFactorsAndModifiers_FollowTheSignOfTheLoad)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), ILoadFactors, pLoadFactors);
         GET_IFACE2(session.GetBroker(), ILoadModifiers, pLoadModifiers);

         // different factors for every load, so none can take the place of another
         CLoadFactors factors = *pLoadFactors->GetLoadFactors();
         factors.SetCR(pgsTypes::StrengthI, 0.85, 1.20);
         factors.SetRE(pgsTypes::StrengthI, 0.75, 1.15);
         factors.SetSH(pgsTypes::StrengthI, 0.80, 1.30);
         factors.SetPS(pgsTypes::StrengthI, 0.90, 1.10);
         pLoadFactors->SetLoadFactors(factors);

         // the product of the load modifiers is more than 1.0
         pLoadModifiers->SetDuctilityFactor(ILoadModifiers::Level::High, 1.05);
         pLoadModifiers->SetRedundancyFactor(ILoadModifiers::Level::High, 1.05);
         pLoadModifiers->SetImportanceFactor(ILoadModifiers::Level::Low, 0.95);
         CheckLimitStateCombinations(session);

         // the product is 0.9025, less than the lower limit of 0.95
         pLoadModifiers->SetDuctilityFactor(ILoadModifiers::Level::Low, 0.95);
         pLoadModifiers->SetRedundancyFactor(ILoadModifiers::Level::Normal, 1.0);
         CheckLimitStateCombinations(session);
      }

      // A limit state reaction is the factored sum of the reactions of its load combinations. In a time-step analysis these include
      // creep, shrinkage and relaxation. The bearing at an abutment, or at an interior pier of a spliced girder, has the reaction of the pier.
      TEST_METHOD(LimitStateReactions_IncludeTimeDependentCombinations)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), IReactions, pReactions);
         GET_IFACE2(session.GetBroker(), IBearingDesign, pBearings);
         GET_IFACE2(session.GetBroker(), ILimitStateForces, pLimitStates);
         GET_IFACE2(session.GetBroker(), ILoadFactors, pLoadFactors);
         GET_IFACE2(session.GetBroker(), IIntervals, pIntervals);
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         const CGirderKey girderKey(0, 0);
         const auto bat = pgsTypes::ContinuousSpan;
         const IntervalIndexType intervalIdx = pIntervals->GetLiveLoadInterval() - 1; // no live load yet
         const PierIndexType nPiers = pBridge->GetPierCount();
         const CLoadFactors* pFactors = pLoadFactors->GetLoadFactors();

         for (PierIndexType pierIdx = 0; pierIdx < nPiers; pierIdx++)
         {
            ReactionLocation location;
            location.PierIdx = pierIdx;
            location.GirderKey = girderKey;
            location.Face = pierIdx == 0 ? rftAhead : (pierIdx == nPiers - 1 ? rftBack : rftMid);

            std::map<LoadingCombinationType, Float64> R;
            for (const auto combo : { lcDC, lcDW, lcCR, lcSH, lcRE, lcPS })
            {
               const auto text = L"pier " + std::to_wstring(pierIdx) + L", combination " + std::to_wstring(combo);
               for (const auto resultsType : { rtIncremental, rtCumulative })
               {
                  R[combo] = pReactions->GetReaction(girderKey, pierIdx, pgsTypes::stPier, intervalIdx, combo, bat, resultsType).Fy;
                  Assert::AreEqual(R[combo], pBearings->GetBearingCombinedReaction(intervalIdx, location, combo, bat, resultsType), 0.01, text.c_str());
               }
            }
            Assert::IsTrue(100.0 < fabs(R[lcCR]) + fabs(R[lcSH]), L"the test needs restraint reactions"); // N

            for (const auto limitState : { pgsTypes::ServiceI, pgsTypes::StrengthI })
            {
               Float64 DCmin, DCmax, DWmin, DWmax, CRmin, CRmax, SHmin, SHmax, REmin, REmax, PSmin, PSmax;
               pFactors->GetDC(limitState, &DCmin, &DCmax);
               pFactors->GetDW(limitState, &DWmin, &DWmax);
               pFactors->GetCR(limitState, &CRmin, &CRmax);
               pFactors->GetSH(limitState, &SHmin, &SHmax);
               pFactors->GetRE(limitState, &REmin, &REmax);
               pFactors->GetPS(limitState, &PSmin, &PSmax);
               const auto factor = [](Float64 R, Float64 min, Float64 max) { return R * (0 <= R ? max : min); }; // the minimum factor if it reduces the maximum
               const Float64 expected = factor(R[lcDC], DCmin, DCmax) + factor(R[lcDW], DWmin, DWmax) + factor(R[lcCR], CRmin, CRmax)
                  + factor(R[lcSH], SHmin, SHmax) + factor(R[lcRE], REmin, REmax) + factor(R[lcPS], PSmin, PSmax);

               const auto text = L"pier " + std::to_wstring(pierIdx) + L", limit state " + std::to_wstring(limitState);
               Float64 Rmin, Rmax;
               pLimitStates->GetLSReaction(intervalIdx, limitState, pierIdx, girderKey, bat, true, &Rmin, &Rmax);
               Assert::AreEqual(expected, Rmax, 1.0, text.c_str());

               Float64 bearingMin, bearingMax;
               pBearings->GetBearingLimitStateReaction(intervalIdx, location, limitState, bat, true, &bearingMin, &bearingMax);
               Assert::AreEqual(Rmin, bearingMin, 1.0, text.c_str());
               Assert::AreEqual(Rmax, bearingMax, 1.0, text.c_str());
            }
         }
      }

      // A load that can't be created is never left out without notice
      TEST_METHOD(ExternalLoads_ThatCantBeCreated_AreRefused)
      {
         for (const auto* model : { L"SimpleSpan.pgs", L"TimeStep.pgs" })
         {
            ProjectSession session(ProjectSession::GetModelFolder() / model);
            GET_IFACE2(session.GetBroker(), IExternalLoading, pLoading);
            GET_IFACE2(session.GetBroker(), IIntervals, pIntervals);
            GET_IFACE2(session.GetBroker(), IBridge, pBridge);
            using X = WBFL::System::XProgrammingError;
            const GirderIndexType lineIdx = 0;
            const CSegmentKey segmentKey(0, lineIdx, 0);
            const IntervalIndexType releaseIdx = pIntervals->GetPrestressReleaseInterval(segmentKey), liveIdx = pIntervals->GetLiveLoadInterval();
            for (const IntervalIndexType intervalIdx : { releaseIdx, liveIdx })
            {
               const auto [start, middle, end] = GetStartMiddleAndEnd(session, intervalIdx == releaseIdx ? POI_RELEASED_SEGMENT : POI_ERECTED_SEGMENT, segmentKey);
               Assert::ExpectException<X>([&] { pLoading->CreateConcentratedLoad(intervalIdx, _T("Unknown"), middle, 0, -1, 0); });
               Assert::ExpectException<X>([&] { pLoading->CreateUniformLoad(intervalIdx, _T("Unknown"), start, end, 0, -1); });
               Assert::ExpectException<X>([&] { pLoading->CreateInitialStrainLoad(intervalIdx, _T("Unknown"), start, end, 0.001, 0); });
               Assert::ExpectException<X>([&] { pLoading->CreateUniformLoad(intervalIdx, pgsTypes::pftSlab, end, start, 0, -1); }, L"wrong order");
               Assert::ExpectException<X>([&] { pLoading->CreateConcentratedLoad(intervalIdx, pgsTypes::pftSlab, pgsPointOfInterest(), 0, -1, 0); });
               Assert::ExpectException<X>([&] { pLoading->CreateConcentratedLoad(pIntervals->GetIntervalCount(), pgsTypes::pftSlab, middle, 0, -1, 0); });
               Assert::ExpectException<X>([&] { pLoading->CreateConcentratedLoad(releaseIdx - 1, pgsTypes::pftSlab, middle, 0, -1, 0); });
            }

            Assert::ExpectException<X>([&] { pLoading->CreateLoading(pBridge->GetGirderlineCount(), _T("Mine")); });
            Assert::ExpectException<X>([&] { pLoading->CreateLoading(lineIdx, _T("")); });
            Assert::ExpectException<X>([&] { pLoading->AddLoadingToLoadCombination(lineIdx, _T("Unknown"), lcDC); });

            pLoading->CreateLoading(lineIdx, _T("Mine"));
            for (const auto combo : { lcDC, lcDW, lcDWRating, lcDWp, lcDWf })
            {
               pLoading->AddLoadingToLoadCombination(lineIdx, _T("Mine"), combo);
            }
         }
      }

      TEST_METHOD(PermanentStrands_AreDividedInStraightAndHarped)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs"); // odd numbers of harped strands are allowed
         GET_IFACE2(session.GetBroker(), IStrandGeometry, pStrands);
         const auto none = pStrands->ComputeNumPermanentStrands(0, Segment);
         Assert::IsTrue(none && none->Straight == 0 && none->Harped == 0);

         const StrandIndexType nMax = pStrands->GetMaxNumPermanentStrands(Segment);
         IndexType nValid = 0;
         for (StrandIndexType n = pStrands->GetNextNumPermanentStrands(Segment, 0); n != INVALID_INDEX && n <= nMax; n = pStrands->GetNextNumPermanentStrands(Segment, n))
         {
            const auto count = pStrands->ComputeNumPermanentStrands(n, Segment);
            Assert::IsTrue(count.has_value());
            Assert::AreEqual(n, count->Straight + count->Harped);
            nValid++;
         }
         Assert::IsTrue(1 < nValid);

         // more than the girder can have
         for (StrandIndexType n = nMax + 1; n < nMax + 5; n++)
         {
            Assert::IsFalse(pStrands->ComputeNumPermanentStrands(n, Segment).has_value());
         }
      }

      TEST_METHOD(DistributionFactors_AreTheOnesUsedInTheAnalysis)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), ILiveLoadDistributionFactors, pFactors);
         const CSpanKey spanKey(0, Segment.girderIndex);
         const auto factors = pFactors->GetDFResults(spanKey, pgsTypes::StrengthI);
         Assert::IsTrue(0 < factors.PositiveMoment.Controlling && 0 < factors.Shear.Controlling);
         Assert::AreEqual(pFactors->GetMomentDistFactor(spanKey, pgsTypes::StrengthI), factors.PositiveMoment.Controlling, 1e-9);
         Assert::AreEqual(pFactors->GetShearDistFactor(spanKey, pgsTypes::StrengthI), factors.Shear.Controlling, 1e-9);
         Assert::AreNotEqual(factors.PositiveMoment.SingleLane, factors.PositiveMoment.MultipleLanes);
         Assert::AreEqual((std::max)(factors.PositiveMoment.SingleLane, factors.PositiveMoment.MultipleLanes), factors.PositiveMoment.Controlling, 1e-9);
      }

      TEST_METHOD(ASpan_IsFoundByItsStation)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         const Float64 first = pBridge->GetPierStation(0), last = pBridge->GetPierStation(1);
         Assert::IsTrue(pBridge->GetSpan((first + last) / 2) == SpanIndexType(0));
         Assert::IsFalse(pBridge->GetSpan(first - 1).has_value());
         Assert::IsFalse(pBridge->GetSpan(last + 1).has_value());
      }

      // The kern is measured to the top of the girder, unless tendons are stressed after the deck is composite
      TEST_METHOD(LowerKern_IsForTheTopOfTheGirderUnlessTheDeckIsPrestressed)
      {
         for (const bool isDeckPrestressed : { false, true })
         {
            ProjectSession session(ProjectSession::GetModelFolder() / (isDeckPrestressed ? L"SplicedGirder.spl" : L"SimpleSpan.pgs"));
            GET_IFACE2(session.GetBroker(), IPrecompressedTensileZone, pZone);
            GET_IFACE2(session.GetBroker(), IIntervals, pIntervals);
            GET_IFACE2(session.GetBroker(), ISectionProperties, pSection);
            Assert::AreEqual(isDeckPrestressed, pZone->IsDeckPrecompressed(Segment));

            const auto poi = std::get<1>(GetStartMiddleAndEnd(session, POI_ERECTED_SEGMENT));
            const auto type = pgsTypes::sptGross;
            const auto last = pIntervals->GetIntervalCount() - 1;
            const Float64 Y = pSection->GetY(type, last, poi, isDeckPrestressed ? pgsTypes::TopDeck : pgsTypes::TopGirder);
            Assert::AreNotEqual(pSection->GetY(type, last, poi, pgsTypes::TopDeck), pSection->GetY(type, last, poi, pgsTypes::TopGirder));
            Assert::AreEqual(pSection->GetIxx(type, last, poi) / (pSection->GetAg(type, last, poi) * fabs(Y)), pSection->GetKb(type, last, poi), 1.0e-9);

            // without the deck, it is always the top of the girder
            const auto release = pIntervals->GetPrestressReleaseInterval(Segment);
            Assert::AreEqual(fabs(pSection->GetS(type, release, poi, pgsTypes::TopGirder)) / pSection->GetAg(type, release, poi), pSection->GetKb(type, release, poi), 1.0e-9);
         }
      }

      TEST_METHOD(DeflectionsDueToTemporaryStrands_DontNeedAnIdOfThePointOfInterest)
      {
         // The KDOT exporter asks for deflections at locations that aren't points of interest of the project
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         GET_IFACE2(session.GetBroker(), IStrandGeometry, pStrands);
         GET_IFACE2(session.GetBroker(), ICamber, pCamber);
         bool bTested = false;
         for (GirderIndexType gdrIdx = 0; gdrIdx < pBridge->GetGirderCount(0); gdrIdx++)
         {
            const CSegmentKey segmentKey(0, gdrIdx, 0);
            if (pStrands->GetStrandCount(segmentKey, pgsTypes::Temporary) == 0)
               continue;

            const auto [start, middle, end] = GetStartMiddleAndEnd(session, POI_ERECTED_SEGMENT, segmentKey);
            const pgsPointOfInterest withoutId(segmentKey, middle.GetDistFromStart());
            Assert::IsTrue(withoutId.GetID() == INVALID_ID);
            const Float64 release = pCamber->GetReleaseTempPrestressDeflection(middle);
            Assert::IsTrue(release != 0);
            Assert::AreEqual(release, pCamber->GetReleaseTempPrestressDeflection(withoutId), 1.0e-9);
            Assert::AreEqual(pCamber->GetInitialTempPrestressDeflection(middle, pgsTypes::pddErected), pCamber->GetInitialTempPrestressDeflection(withoutId, pgsTypes::pddErected), 1.0e-9);
            Assert::AreEqual(pCamber->GetExcessCamber(middle, pgsTypes::CreepTime::Max), pCamber->GetExcessCamber(withoutId, pgsTypes::CreepTime::Max), 1.0e-9);
            bTested = true;
         }
         Assert::IsTrue(bTested, L"the model has no girder with temporary strands");
      }

      TEST_METHOD(APointOfInterest_IsFoundByItsStation)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         GET_IFACE2(session.GetBroker(), IPointOfInterest, pPoi);
         const auto [start, middle, end] = GetStartMiddleAndEnd(session, POI_ERECTED_SEGMENT);
         Float64 station, offset;
         pBridge->GetStationAndOffset(middle, &station, &offset);

         const auto onSegment = pPoi->GetPointOfInterest(Segment, station, std::nullopt);
         Assert::IsTrue(onSegment.has_value());
         Assert::AreEqual(middle.GetDistFromStart(), onSegment->GetDistFromStart(), 0.001);
         const auto onGirder = pPoi->GetPointOfInterest(CGirderKey(Segment), station, std::nullopt, false);
         Assert::IsTrue(onGirder && onGirder->GetSegmentKey().IsEqual(Segment));

         const Float64 beyond = pBridge->GetPierStation(1) + 10;
         Assert::IsFalse(pPoi->GetPointOfInterest(Segment, beyond, std::nullopt).has_value());
         Assert::IsFalse(pPoi->GetPointOfInterest(CGirderKey(Segment), beyond, std::nullopt, false).has_value());
      }

      TEST_METHOD(AClosureJoint_IsFoundByAPointOfInterest)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SplicedGirder.spl");
         GET_IFACE2(session.GetBroker(), IPointOfInterest, pPoi);
         PoiList vPoi;
         pPoi->GetPointsOfInterest(CSegmentKey(0, 0, ALL_SEGMENTS), &vPoi);
         IndexType nInJoint = 0, nOnSegment = 0;
         for (const pgsPointOfInterest& poi : vPoi)
         {
            const auto closureKey = pPoi->GetClosureJoint(poi);
            if (poi.HasAttribute(POI_CLOSURE)) Assert::IsTrue(closureKey.has_value());
            if (closureKey)
            {
               nInJoint++;
               Assert::IsTrue(closureKey->IsEqual(poi.GetSegmentKey()), L"a joint has the key of the segment before it");
            }
            else
            {
               nOnSegment++;
            }
         }
         Assert::IsTrue(0 < nInJoint && 0 < nOnSegment);
      }

      // The bonded region is where the bond is, measured from the start of the segment. It isn't the debonded lengths.
      TEST_METHOD(ADebondedStrand_HasItsBondedRegion)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IBridge, pBridge);
         GET_IFACE2(session.GetBroker(), IStrandGeometry, pStrands);
         GET_IFACE2(session.GetBroker(), ISegmentData, pSegmentData);
         auto strands = *pSegmentData->GetStrandData(Segment);
         strands.SetHarpedStraightNstrands(4, 0);
         strands.SetDebonding(pgsTypes::Straight, {});
         pSegmentData->SetStrandData(Segment, strands);
         Assert::IsFalse(pStrands->GetBondedRegion(Segment, 0, pgsTypes::Straight, nullptr).has_value());

         CDebondData debond;
         debond.strandTypeGridIdx = 0;
         debond.Length = { 2.0, 3.0 };
         strands.IsSymmetricDebond(false);
         strands.SetDebonding(pgsTypes::Straight, { debond });
         pSegmentData->SetStrandData(Segment, strands);
         const auto bond = pStrands->GetBondedRegion(Segment, 0, pgsTypes::Straight, nullptr);
         Assert::IsTrue(bond.has_value());
         Assert::AreEqual(2.0, bond->Start, 1e-9);
         Assert::AreEqual(pBridge->GetSegmentLength(Segment) - 3.0, bond->End, 1e-9);
         Assert::IsFalse(pStrands->GetBondedRegion(Segment, pStrands->GetStrandCount(Segment, pgsTypes::Straight) - 1, pgsTypes::Straight, nullptr).has_value());
      }

      TEST_METHOD(FabricationOptimization_HasNoDetailsWhenItCantBeDone)
      {
         {
            ProjectSession session(ProjectSession::GetModelFolder() / L"TimeStep.pgs");
            GET_IFACE2(session.GetBroker(), IFabricationOptimization, pFabrication);
            Assert::IsFalse(pFabrication->GetFabricationOptimizationDetails(CSegmentKey(0, 0, 0)).has_value(), L"time-step losses");
         }
         {
            ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
            GET_IFACE2(session.GetBroker(), IFabricationOptimization, pFabrication);
            Assert::IsTrue(pFabrication->GetFabricationOptimizationDetails(Segment).has_value());
         }
      }

      // The choices of an engineer when the distribution factor equations can't be used for a bridge, without a window
      TEST_METHOD(DistributionFactorsOutOfRange_CanBeResolved)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         auto pBroker = session.GetBroker();
         GET_IFACE2(pBroker, IBridgeDescription, pBridge);
         GET_IFACE2(pBroker, ILiveLoads, pLiveLoads);
         GET_IFACE2(pBroker, ILiveLoadDistributionFactors, pLLDF);
         GET_IFACE2(pBroker, IDistributionFactorInput, pInput);
         GET_IFACE2(pBroker, IEAFStatusCenter, pStatusCenter);
         const CSpanKey span(0, 1);
         const auto getFactor = [&] { return pLLDF->GetMomentDistFactor(span, pgsTypes::StrengthI); };

         // the equations are for spans up to 240 ft
         pInput->SetMethod(pgsTypes::Calculated, WBFL::LRFD::RangeOfApplicabilityAction::Enforce);
         pBridge->SetSpanLength(0, WBFL::Units::ConvertToSysUnits(250.0, WBFL::Units::Measure::Feet));
         const auto findItem = [&]() -> StatusItemIDType
         {
            for (auto id : pStatusCenter->GetItems()) if (pStatusCenter->GetEntry(id).Finding.Rule == _T("PGS.LiveLoad.RangeOfApplicability")) return id;
            return INVALID_ID;
         };
         const auto makeItem = [&]
         {
            Assert::ExpectException<PGS::XUnwind>([&] { getFactor(); });
            const auto id = findItem();
            Assert::IsTrue(id != INVALID_ID, L"the factors can't be calculated");
            return id;
         };

         auto id = makeItem();
         const auto entry = pStatusCenter->GetEntry(id);
         Assert::AreEqual(size_t(4), entry.Resolutions.size());
         Assert::IsTrue(entry.Finding.Message.find(_T("for the following reason")) != std::_tstring::npos, entry.Finding.Message.c_str());
         Assert::IsFalse(pStatusCenter->CanRemove(id));

         // the lever rule, and Undo puts everything back
         const auto txnCount = session.GetTxnManager().GetTxnCount();
         pStatusCenter->Resolve(id, _T("LeverRule"));
         Assert::AreEqual(txnCount + 1, session.GetTxnManager().GetTxnCount(), L"one step");
         Assert::IsTrue(findItem() == INVALID_ID, L"the agent removed the item");
         const auto leverRule = getFactor();
         session.GetTxnManager().Undo();
         id = makeItem();

         // the values are calculated without a change of the project
         const auto table = pInput->Calculate(pgsTypes::LeverRule, WBFL::LRFD::RangeOfApplicabilityAction::Ignore);
         Assert::IsTrue(pgsTypes::Calculated == pBridge->GetBridgeDescription()->GetDistributionFactorMethod());
         Assert::IsTrue(WBFL::LRFD::RangeOfApplicabilityAction::Enforce == pLiveLoads->GetRangeOfApplicabilityAction());
         const auto row = std::ranges::find_if(table.Spans, [&](const auto& r) { return r.Span == span; });
         Assert::AreEqual(leverRule, row->PositiveMoment.Strength, 0.00005);

         // entered factors, filled in with the lever rule
         id = makeItem();
         pStatusCenter->Resolve(id, _T("DirectInput"), { { _T("fill"), _T("LeverRule") } });
         Assert::IsTrue(pgsTypes::DirectlyInput == pBridge->GetBridgeDescription()->GetDistributionFactorMethod());
         Assert::AreEqual(row->PositiveMoment.Strength, getFactor());
         session.GetTxnManager().Undo();

         // one value for all
         id = makeItem();
         Assert::ExpectException<PGS::XInput>([&] { pStatusCenter->Resolve(id, _T("DirectInput"), { { _T("fill"), _T("OneValue") } }); });
         Assert::ExpectException<PGS::XInput>([&] { pStatusCenter->Resolve(id, _T("DirectInput"), { { _T("fill"), _T("OneValue") }, { _T("value"), _T("-1") } }); });
         Assert::IsTrue(pgsTypes::Calculated == pBridge->GetBridgeDescription()->GetDistributionFactorMethod(), L"nothing changed");
         pStatusCenter->Resolve(id, _T("DirectInput"), { { _T("fill"), _T("OneValue") }, { _T("value"), _T("0.65") } });
         Assert::AreEqual(0.65, getFactor());
         Assert::AreEqual(0.65, pLLDF->GetShearDistFactor(span, pgsTypes::FatigueI));
         session.GetTxnManager().Undo();

         // the equations, with and without the lever rule
         for (auto resolution : { _T("IgnoreLimits"), _T("LeverRuleOutsideLimits") })
         {
            pStatusCenter->Resolve(makeItem(), resolution);
            Assert::IsTrue(0 < getFactor());
            session.GetTxnManager().Undo();
         }
      }

      TEST_METHOD(DistributionFactorRows_OfGirdersThatDontExist_AreRemoved)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         GET_IFACE2(session.GetBroker(), IDistributionFactorInput, pInput);
         DistributionFactorTable rows;
         rows.Spans = { { CSpanKey(0, 99) }, { CSpanKey(0, 1) } }; // the first one used to shift the factors of the others by one row
         const auto table = pInput->Calculate(pgsTypes::LeverRule, WBFL::LRFD::RangeOfApplicabilityAction::Ignore, rows);
         Assert::AreEqual(size_t(1), table.Spans.size());
         Assert::AreEqual(GirderIndexType(1), table.Spans.front().Span.girderIndex);
         Assert::IsTrue(0 < table.Spans.front().Shear.Fatigue);
         Assert::ExpectException<PGS::XInput>([&] { pInput->Enter(rows); });
      }

      // The item finds its load by ID. It used to edit the load with that position in the list, which is another load after one is deleted.
      TEST_METHOD(ALoadThatIsNotOnTheBridge_CanBeDeletedFromItsItem)
      {
         ProjectSession session(ProjectSession::GetModelFolder() / L"SimpleSpan.pgs");
         auto pBroker = session.GetBroker();
         GET_IFACE2(pBroker, IUserDefinedLoadData, pLoads);
         GET_IFACE2(pBroker, IBridgeDescription, pBridge);
         GET_IFACE2(pBroker, IUserDefinedLoads, pLoadsOnBridge);
         GET_IFACE2(pBroker, IEAFStatusCenter, pStatusCenter);

         const auto eventID = pBridge->GetTimelineManager()->GetEventByIndex(pBridge->GetEventCount() - 1)->GetID();
         CPointLoadData load;
         load.m_SpanKey = CSpanKey(0, 1);
         load.m_Fractional = true;
         load.m_Location = 0.5;
         load.m_Magnitude = 1000;
         const auto first = pLoads->GetPointLoadCount();
         pLoads->AddPointLoad(eventID, load);
         load.m_Magnitude = 0; // this load isn't used
         pLoads->AddPointLoad(eventID, load);
         pLoads->DeletePointLoad(first);
         const auto loadID = pLoads->GetPointLoad(first)->m_ID;

         const auto findItem = [&](LPCTSTR rule) -> StatusItemIDType
         {
            pLoadsOnBridge->GetPointLoads(0, CSpanKey(0, 1)); // the loads are checked when they are needed
            for (auto id : pStatusCenter->GetItems()) if (pStatusCenter->GetEntry(id).Finding.Rule == rule) return id;
            return INVALID_ID;
         };
         const auto id = findItem(_T("PGS.Load.ZeroMagnitude"));
         Assert::IsTrue(id != INVALID_ID);
         const auto entry = pStatusCenter->GetEntry(id);
         Assert::AreEqual(_T("PGS.PointLoad"), entry.Location->Part.c_str());
         Assert::AreEqual(std::to_wstring(loadID).c_str(), entry.Location->IDs.front().Value.c_str());
         Assert::IsTrue(pStatusCenter->CanRemove(id));

         const auto txnCount = session.GetTxnManager().GetTxnCount();
         pStatusCenter->Resolve(id, _T("DeleteLoad"));
         Assert::AreEqual(first, pLoads->GetPointLoadCount());
         Assert::AreEqual(txnCount + 1, session.GetTxnManager().GetTxnCount(), L"one step");
         Assert::IsTrue(findItem(_T("PGS.Load.ZeroMagnitude")) == INVALID_ID);
         session.GetTxnManager().Undo();
         Assert::AreEqual(first + 1, pLoads->GetPointLoadCount());
         Assert::IsTrue(findItem(_T("PGS.Load.ZeroMagnitude")) != INVALID_ID);
      }

      // The harped strands follow the bottom of a haunched segment: they go up 0.7116 m in the first 5.1206 m, 0.3032 m in the next 2.5603 m
      // and 0.2425 m in the last 5.1206 m. This isn't the V shape of a typical girder, and it isn't upside down either.
      TEST_METHOD(HarpedStrandsOfAHaunchedSegmentHaveTheirActualSlope)
      {
         const auto folder = ProjectSession::GetModelFolder().parent_path().parent_path() / L"RegressionTest" / L"Current" / L"PGSplice";
         ProjectSession session(folder / L"I82.spl");
         auto pBroker = session.GetBroker();
         GET_IFACE2(pBroker, IStrandGeometry, pStrandGeom);
         const CSegmentKey segmentKey(0, 0, 0);
         Float64 X1, X2, X3, X4;
         pStrandGeom->GetHarpingPointLocations(segmentKey, &X1, &X2, &X3, &X4);
         Assert::AreEqual(7.196, pStrandGeom->GetAvgStrandSlope(pgsPointOfInterest(segmentKey, (X1 + X2) / 2)), 0.02);
         Assert::AreEqual(8.445, pStrandGeom->GetAvgStrandSlope(pgsPointOfInterest(segmentKey, (X2 + X3) / 2)), 0.02);
         Assert::AreEqual(21.11, pStrandGeom->GetAvgStrandSlope(pgsPointOfInterest(segmentKey, (X3 + X4) / 2)), 0.05);
         Assert::AreEqual(7.196, pStrandGeom->GetMaxStrandSlope(segmentKey), 0.02, L"the steepest slope has the least run");

         GET_IFACE2(pBroker, IEAFStatusCenter, pStatusCenter);
         for (auto id : pStatusCenter->GetItems()) Assert::AreNotEqual(_T("PGS.Girder.StrandDrape"), pStatusCenter->GetEntry(id).Finding.Rule.c_str());
      }
   };
}
