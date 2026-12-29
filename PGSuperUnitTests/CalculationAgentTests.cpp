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
#include <IFace/AnalysisResults.h>
#include <IFace/Artifact.h>
#include <IFace/Bridge.h>
#include <IFace/DistributionFactors.h>
#include <IFace/Intervals.h>
#include <IFace/PointOfInterest.h>
#include <IFace/Project.h>
#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/PGSExceptions.h>
#include <LRFD/LiveLoadDistributionFactorBase.h>
#include <Units/Units.h>
#include <System/LogSinks.h>
#include <AgentTools.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <functional>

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
   };
}
