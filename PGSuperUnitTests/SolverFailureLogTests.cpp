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

// Tests of the record of failed section analyses (EngAgent\SolverFailureLog.h)

#include <targetver.h>
#include <RCSection\RCSection.h>
#include <RCSection\XRCSection.h>
#include <Materials\Materials.h>
#include <GeomModel\GeomModel.h>
#include <System\LogSinks.h>
#include <Units\Units.h>
#include "..\EngAgent\SolverFailureLog.h"
#include "CppUnitTest.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::System;
using PGS::SolverFailureLog;
using PGS::CategoryLevelScope;

namespace PGSuperUnitTests
{
   TEST_CLASS(SolverFailureLogTests)
   {
      using Logger = WBFL::System::Logger; // the test framework has a Logger, too
      static constexpr const TCHAR* Category = _T("PGS.Test");
      std::shared_ptr<CaptureLogSink> m_Log;

      static std::shared_ptr<WBFL::RCSection::GeneralSection> CreateBeam()
      {
         using namespace WBFL::Units;
         auto inch = [](Float64 v) {return ConvertToSysUnits(v, Measure::Inch); };
         auto ksi = [](Float64 v) {return ConvertToSysUnits(v, Measure::KSI); };
         auto concrete = std::make_shared<WBFL::Materials::UnconfinedConcreteModel>(_T("Concrete"), ksi(4.0));
         auto rebar = std::make_shared<WBFL::Materials::RebarModel>(_T("Rebar"), ksi(60.0), ksi(29000.0), 0.11);
         auto section = std::make_shared<WBFL::RCSection::GeneralSection>();
         section->AddShape(_T("Beam"), WBFL::Geometry::Rectangle(WBFL::Geometry::Point2d(0, inch(12)), inch(12), inch(24)), concrete, nullptr, nullptr, 1.0, true);
         section->AddShape(_T("Bottom"), WBFL::Geometry::GenericShape(ConvertToSysUnits(4.0, Measure::Inch2), WBFL::Geometry::Point2d(0, inch(3))), rebar, concrete, nullptr, 1.0);
         return section;
      }

      // solvers that can't converge
      static void SolveMomentCapacity(IndexType maxIter)
      {
         WBFL::RCSection::MomentCapacitySolver solver;
         solver.SetSection(CreateBeam());
         solver.SetMaxIterations(maxIter);
         solver.SetTolerance(maxIter == 1 ? 0.0 : 0.1);
         solver.Solve(0.0, 0.0, -0.003, 0.0, WBFL::RCSection::MomentCapacitySolver::SolutionMethod::FixedCompressionStrain);
      }

      static void SolveCrackedSection()
      {
         WBFL::RCSection::CrackedSectionSolver solver;
         solver.SetSection(CreateBeam());
         solver.SetMaxIterations(1);
         solver.SetTolerance(0.0);
         solver.Solve(0.0);
      }

      IndexType Count(LogSeverity severity, std::_tstring_view category) const
      {
         IndexType n = 0;
         for (const auto& record : m_Log->GetRecords())
         {
            if (record.Severity == severity && record.Category == category) n++;
         }
         return n;
      }

   public:
      TEST_METHOD_INITIALIZE(SetUp)
      {
         Logger::Reset();
         m_Log = std::make_shared<CaptureLogSink>();
         Logger::AddSink(m_Log);
      }

      TEST_METHOD_CLEANUP(TearDown)
      {
         Logger::Reset();
      }

      TEST_METHOD(MomentCapacityFailure)
      {
         Assert::ExpectException<WBFL::RCSection::XRCSection>([] {SolveMomentCapacity(1); });
         Assert::AreEqual((IndexType)0, m_Log->GetCount()); // the solver doesn't log by itself

         SolverFailureLog failures(5);
         Assert::IsTrue(failures.LogDetails(Category, _T("Span 1, Girder A"), [] {SolveMomentCapacity(1); }));

         const auto records = m_Log->GetRecords();
         Assert::IsTrue(m_Log->Contains(LogSeverity::Info, Category, _T("Span 1, Girder A")));
         Assert::IsTrue(m_Log->Contains(LogSeverity::Trace, SolverFailureLog::SolverCategory, _T("moment capacity, ")));
         Assert::IsTrue(m_Log->Contains(LogSeverity::Trace, SolverFailureLog::SolverCategory, _T("iteration 1: ")));
         Assert::AreEqual((IndexType)0, Count(LogSeverity::Trace, SolverFailureLog::SliceCategory));

         // the details are between the first and the last record
         Assert::AreEqual((size_t)0, records.front().GetMessage().find(_T("Begin: ")));
         Assert::AreEqual((size_t)0, records.back().GetMessage().find(_T("End: ")));
      }

      TEST_METHOD(CrackedSectionFailure)
      {
         SolverFailureLog failures(5);
         Assert::IsTrue(failures.LogDetails(Category, _T("cracked section, Span 1, Girder A"), [] {SolveCrackedSection(); }));
         Assert::IsTrue(m_Log->Contains(LogSeverity::Trace, SolverFailureLog::SolverCategory, _T("cracked section, iteration 1: ")));
      }

      TEST_METHOD(DetailsAreLimited)
      {
         SolverFailureLog failures(2);
         int nSolved = 0;
         auto solve = [&nSolved] {nSolved++; SolveMomentCapacity(1); };
         Assert::IsTrue(failures.LogDetails(Category, _T("first"), solve));
         Assert::IsTrue(failures.LogDetails(Category, _T("second"), solve));
         const auto nRecords = m_Log->GetCount();
         Assert::IsFalse(failures.LogDetails(Category, _T("third"), solve));
         Assert::IsFalse(failures.LogDetails(Category, _T("fourth"), solve));

         Assert::AreEqual(2, nSolved);
         Assert::AreEqual(nRecords + 1, m_Log->GetCount()); // the limit is logged once
         Assert::IsTrue(m_Log->Contains(LogSeverity::Info, Category, _T("first 2 failed solutions")));
      }

      TEST_METHOD(DetailsAreOffAgainAfterwards)
      {
         SolverFailureLog failures(5);
         failures.LogDetails(Category, _T("test"), [] {SolveMomentCapacity(1); });
         Assert::IsFalse(Logger::GetCategoryLevel(SolverFailureLog::SolverCategory).has_value());
         Assert::IsFalse(Logger::GetCategoryLevel(SolverFailureLog::SliceCategory).has_value());

         const auto nRecords = m_Log->GetCount();
         SolveMomentCapacity(50); // this one works
         Assert::AreEqual(nRecords, m_Log->GetCount());
      }

      TEST_METHOD(SliceRecordsAreKeptIfAskedFor)
      {
         Logger::SetCategoryLevel(SolverFailureLog::SliceCategory, LogSeverity::Trace);
         SolverFailureLog failures(5);
         failures.LogDetails(Category, _T("test"), [] {SolveMomentCapacity(1); });
         Assert::IsTrue(0 < Count(LogSeverity::Trace, SolverFailureLog::SliceCategory));
         Assert::IsTrue(LogSeverity::Trace == Logger::GetCategoryLevel(SolverFailureLog::SliceCategory));
      }

      TEST_METHOD(CategoryLevelIsPutBack)
      {
         // the category has a level of its own
         Logger::SetCategoryLevel(_T("WBFL.RCSection"), LogSeverity::Warning);
         {
            CategoryLevelScope scope(_T("WBFL.RCSection"), LogSeverity::Trace);
            Assert::IsTrue(LogSeverity::Trace == Logger::GetCategoryLevel(_T("WBFL.RCSection")));
         }
         Assert::IsTrue(LogSeverity::Warning == Logger::GetCategoryLevel(_T("WBFL.RCSection")));

         // the level comes from the parent category, and follows it again afterwards
         Logger::ClearCategoryLevel(_T("WBFL.RCSection"));
         Logger::SetCategoryLevel(_T("WBFL"), LogSeverity::Error);
         {
            CategoryLevelScope scope(_T("WBFL.RCSection"), LogSeverity::Trace);
         }
         Assert::IsTrue(LogSeverity::Error == Logger::GetCategoryLevel(_T("WBFL.RCSection")));
         Logger::SetCategoryLevel(_T("WBFL"), LogSeverity::Debug);
         Assert::IsTrue(LogSeverity::Debug == Logger::GetCategoryLevel(_T("WBFL.RCSection")));
      }
   };
}
