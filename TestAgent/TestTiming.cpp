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

#include "stdafx.h"
#include "TestTiming.h"

#include <psapi.h>
#include <intrin.h>
#include <fstream>
#include <iomanip>
#include <sstream>

#pragma comment(lib, "psapi.lib")

namespace
{
   // Converts wide text to UTF-8 for the timing file
   std::string ToUtf8(const std::_tstring& text)
   {
#if defined _UNICODE
      if (text.empty())
      {
         return std::string();
      }
      int size = ::WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), nullptr, 0, nullptr, nullptr);
      std::string result(size, '\0');
      ::WideCharToMultiByte(CP_UTF8, 0, text.c_str(), (int)text.size(), result.data(), size, nullptr, nullptr);
      return result;
#else
      return text;
#endif
   }

   // Seconds between two FILETIMEs (100-nanosecond units)
   double Seconds(const FILETIME& start, const FILETIME& end)
   {
      ULARGE_INTEGER s, e;
      s.LowPart = start.dwLowDateTime; s.HighPart = start.dwHighDateTime;
      e.LowPart = end.dwLowDateTime;   e.HighPart = end.dwHighDateTime;
      return (double)(e.QuadPart - s.QuadPart) * 1.0e-7;
   }

   // Seconds of a FILETIME duration (used for CPU times)
   double Seconds(const FILETIME& duration)
   {
      ULARGE_INTEGER d;
      d.LowPart = duration.dwLowDateTime; d.HighPart = duration.dwHighDateTime;
      return (double)d.QuadPart * 1.0e-7;
   }

   // An index for the timing file: blank when it doesn't apply
   std::string IndexText(IndexType idx)
   {
      return idx == INVALID_INDEX ? std::string() : std::to_string(idx);
   }
}

CTestTiming::Session::Session(CTestTiming& timing, const std::_tstring& resultsFile, const std::_tstring& command, const std::_tstring& modelFile) noexcept :
   m_Timing(timing)
{
   try
   {
      m_Timing.BeginSession(resultsFile, command, modelFile);
   }
   catch (...)
   {
      // Timing is diagnostic only: a failure here must not affect the test
   }
}

CTestTiming::Session::~Session()
{
   m_Timing.EndSession();
}

CTestTiming::Step::Step(CTestTiming& timing, LPCTSTR strStep, IndexType grpIdx, IndexType gdrIdx, IndexType segIdx) noexcept :
   m_Timing(timing), m_strStep(strStep), m_GroupIdx(grpIdx), m_GirderIdx(gdrIdx), m_SegmentIdx(segIdx),
   m_Depth(timing.m_StepDepth++), m_Start(std::chrono::steady_clock::now())
{
}

CTestTiming::Step::~Step()
{
   auto end = std::chrono::steady_clock::now();
   m_Timing.m_StepDepth--;

   if (m_Timing.m_SessionDepth == 0)
   {
      return; // not within a session (a test run some other way): nothing to record
   }

   try
   {
      Record record;
      record.Sequence = m_Timing.m_Records.size() + 1;
      record.Step = m_strStep;
      record.GroupIdx = m_GroupIdx;
      record.GirderIdx = m_GirderIdx;
      record.SegmentIdx = m_SegmentIdx;
      record.Depth = m_Depth;
      record.bFirstCall = m_Timing.m_StepsSeen.insert(record.Step).second;
      record.Seconds = std::chrono::duration<double>(end - m_Start).count();
      m_Timing.m_Records.push_back(record);
   }
   catch (...)
   {
      // Timing is diagnostic only: a destructor must not throw, and a failure here must not affect the test
   }
}

void CTestTiming::BeginSession(const std::_tstring& resultsFile, const std::_tstring& command, const std::_tstring& modelFile)
{
   if (m_SessionDepth++ != 0)
   {
      return; // nested: joins the outermost session
   }

   m_SessionStart = std::chrono::steady_clock::now();
   m_SessionStartTsc = __rdtsc();
   if (!::QueryProcessCycleTime(::GetCurrentProcess(), &m_SessionStartCycles))
   {
      m_SessionStartCycles = 0;
   }
   m_Records.clear();
   m_StepsSeen.clear();
   m_Command = command;
   m_ModelFile = modelFile;

   m_TimingFile = resultsFile;
   auto pos = m_TimingFile.find_last_of(_T("."));
   auto slash = m_TimingFile.find_last_of(_T("\\/"));
   if (pos != std::_tstring::npos && (slash == std::_tstring::npos || slash < pos))
   {
      m_TimingFile.erase(pos);
   }
   m_TimingFile += _T(".timing");

   // Time from process creation to here: program start-up and opening the file (including conversion of old formats)
   FILETIME creation, exitTime, kernel, user, now;
   if (::GetProcessTimes(::GetCurrentProcess(), &creation, &exitTime, &kernel, &user))
   {
      ::GetSystemTimeAsFileTime(&now);
      m_ProcessStartToTest = Seconds(creation, now);
   }
   else
   {
      m_ProcessStartToTest = -1;
   }
}

void CTestTiming::EndSession() noexcept
{
   if (m_SessionDepth == 0 || --m_SessionDepth != 0)
   {
      return;
   }

   try
   {
      Write();
   }
   catch (...)
   {
      // Timing is diagnostic only: a failure to write the timing file must not affect the test
   }
}

void CTestTiming::Write() const
{
   double testTotal = std::chrono::duration<double>(std::chrono::steady_clock::now() - m_SessionStart).count();
   unsigned __int64 endTsc = __rdtsc();
   ULONG64 endCycles = 0;
   BOOL bCycles = ::QueryProcessCycleTime(::GetCurrentProcess(), &endCycles);

   std::ostringstream os;
   os << std::fixed << std::setprecision(3);
   os << "# PGSuper TestAgent timing, format 2" << std::endl;
   os << "# command=" << ToUtf8(m_Command) << std::endl;
   os << "# model=" << ToUtf8(m_ModelFile) << std::endl;
   os << "# process_start_to_test_s=" << m_ProcessStartToTest << std::endl;
   os << "# test_total_s=" << testTotal << std::endl;

   // Processor time during the test, from the cycles Windows counts for the process's threads at every
   // context switch. GetProcessTimes (cpu_user_s, cpu_kernel_s below) is sampled at clock ticks and was
   // found to report about half the real processor time (2026-12-16, checked against an ETW trace).
   // The cycles are counted with the processor's time stamp counter, which runs at a constant rate on
   // current processors, so they are converted to seconds with that rate, measured over the test.
   if (bCycles && m_SessionStartCycles != 0 && 0.1 < testTotal && m_SessionStartTsc < endTsc)
   {
      double tscRate = (double)(endTsc - m_SessionStartTsc) / testTotal; // counts per second
      ULONG64 testCycles = endCycles - m_SessionStartCycles;
      double testCpu = (double)testCycles / tscRate;
      os << "# test_cpu_cycles=" << testCycles << std::endl;
      os << "# tsc_mhz=" << tscRate * 1.0e-6 << std::endl;
      os << "# test_cpu_s=" << testCpu << std::endl;
      os << "# test_cpu_use=" << testCpu / testTotal << std::endl; // 1.0 is one processor busy for the whole test
   }

   FILETIME creation, exitTime, kernel, user;
   if (::GetProcessTimes(::GetCurrentProcess(), &creation, &exitTime, &kernel, &user))
   {
      os << "# cpu_user_s=" << Seconds(user) << std::endl;
      os << "# cpu_kernel_s=" << Seconds(kernel) << std::endl;
   }

   PROCESS_MEMORY_COUNTERS pmc;
   if (::GetProcessMemoryInfo(::GetCurrentProcess(), &pmc, sizeof(pmc)))
   {
      os << "# peak_working_set_mb=" << (double)pmc.PeakWorkingSetSize / (1024.0 * 1024.0) << std::endl;
      os << "# peak_pagefile_mb=" << (double)pmc.PeakPagefileUsage / (1024.0 * 1024.0) << std::endl;
   }

   os << "seq,group,girder,segment,step,depth,first_call,seconds" << std::endl;
   for (const auto& record : m_Records)
   {
      os << record.Sequence << ","
         << IndexText(record.GroupIdx) << ","
         << IndexText(record.GirderIdx) << ","
         << IndexText(record.SegmentIdx) << ","
         << ToUtf8(record.Step) << ","
         << record.Depth << ","
         << (record.bFirstCall ? 1 : 0) << ","
         << record.Seconds << std::endl;
   }

   std::ofstream file(m_TimingFile.c_str(), std::ios::out | std::ios::trunc | std::ios::binary);
   file << os.str();
}
