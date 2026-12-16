///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
// Copyright (C) 1999-2026  Washington State Department of Transportation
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

#include <chrono>
#include <set>
#include <string>
#include <vector>

/// @brief Records how long each step of a regression test takes and writes a timing file.
///
/// Used by the regression runner (RegressionTest\RunRegression.js, RegTimingSummary.js) to find where the time goes.
/// A Session spans one test command (/TestR, /TxDT, ...). Step objects time each test step for one segment.
/// When the outermost Session ends, a file named after the results file with the extension ".timing" is written
/// next to the results. The file isn't compared in WinMerge (the filter is *.dbr;*.test).
///
/// File format (UTF-8 text):
///   lines starting with # hold name=value pairs about the run (command, model, process start to test start,
///   test total, CPU time, peak memory);
///   then a CSV table: seq,group,girder,segment,step,depth,first_call,seconds
///   first_call is 1 for the first time a step runs in the process: that call pays for work shared with later
///   calls (e.g. the analysis models), so later calls show the per-girder cost.
///
/// Timing adds negligible overhead: a clock read at the start and end of each step.
class CTestTiming
{
public:
   CTestTiming() = default;
   CTestTiming(const CTestTiming&) = delete;
   CTestTiming& operator=(const CTestTiming&) = delete;

   /// @brief Times one test command. Nested sessions join the outermost one.
   class Session
   {
   public:
      /// @param timing the timing record of the test agent
      /// @param resultsFile the test's results file; the timing file gets the same name with the extension ".timing"
      /// @param command the test command, e.g. "TestR" or "TxDT"
      /// @param modelFile the model being tested
      Session(CTestTiming& timing, const std::_tstring& resultsFile, const std::_tstring& command, const std::_tstring& modelFile) noexcept;
      ~Session();
      Session(const Session&) = delete;
      Session& operator=(const Session&) = delete;
   private:
      CTestTiming& m_Timing;
   };

   /// @brief Times one step of a test, from construction to destruction (including when an exception unwinds).
   class Step
   {
   public:
      Step(CTestTiming& timing, LPCTSTR strStep, IndexType grpIdx, IndexType gdrIdx, IndexType segIdx) noexcept;
      ~Step();
      Step(const Step&) = delete;
      Step& operator=(const Step&) = delete;
   private:
      CTestTiming& m_Timing;
      LPCTSTR m_strStep;
      IndexType m_GroupIdx;
      IndexType m_GirderIdx;
      IndexType m_SegmentIdx;
      IndexType m_Depth;
      std::chrono::steady_clock::time_point m_Start;
   };

private:
   struct Record
   {
      IndexType Sequence;
      std::_tstring Step;
      IndexType GroupIdx;
      IndexType GirderIdx;
      IndexType SegmentIdx;
      IndexType Depth;
      bool bFirstCall;
      double Seconds;
   };

   void BeginSession(const std::_tstring& resultsFile, const std::_tstring& command, const std::_tstring& modelFile);
   void EndSession() noexcept;
   void Write() const;

   IndexType m_SessionDepth = 0;
   IndexType m_StepDepth = 0;
   std::_tstring m_TimingFile;
   std::_tstring m_Command;
   std::_tstring m_ModelFile;
   std::chrono::steady_clock::time_point m_SessionStart;
   ULONG64 m_SessionStartCycles = 0; // QueryProcessCycleTime at the start of the test; 0 if unknown
   unsigned __int64 m_SessionStartTsc = 0; // processor time stamp counter at the start of the test, to find its rate
   double m_ProcessStartToTest = -1; // seconds from process creation to the start of the test (start-up and file loading); -1 if unknown
   std::vector<Record> m_Records;
   std::set<std::_tstring> m_StepsSeen;
};

/// Times the rest of the enclosing scope as one step of a test, for the given segment key.
#define TEST_TIMING_STEP(_step_, _segmentKey_) CTestTiming::Step _test_timing_step_(m_Timing, _T(_step_), (_segmentKey_).groupIndex, (_segmentKey_).girderIndex, (_segmentKey_).segmentIndex)

/// Times the rest of the enclosing scope as one step of a test, for the given girder key.
#define TEST_TIMING_GIRDER_STEP(_step_, _girderKey_) CTestTiming::Step _test_timing_step_(m_Timing, _T(_step_), (_girderKey_).groupIndex, (_girderKey_).girderIndex, INVALID_INDEX)

/// Times the rest of the enclosing scope as one step of a test that isn't for a particular girder.
#define TEST_TIMING_BRIDGE_STEP(_step_) CTestTiming::Step _test_timing_step_(m_Timing, _T(_step_), INVALID_INDEX, INVALID_INDEX, INVALID_INDEX)
