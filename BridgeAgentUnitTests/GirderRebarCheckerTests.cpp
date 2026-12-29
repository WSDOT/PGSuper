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

// Tests of the check of the longitudinal bars of a girder (BridgeAgent\GirderRebarChecker.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <GirderRebarChecker.h>
#include <PsgLib/SplicedGirderData.h>
#include <PsgLib/PrecastSegmentData.h>
#include <Units/Convert.h>
#include <ThreeGirderBridge.h>
#include <System/ExpectThrow.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::GenericBridge;
namespace Fixture = GenericBridgeModelUnitTests::ThreeGirderBridge;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(GirderRebarCheckerTests)
   {
      static Float64 Inch(Float64 value) { return WBFL::Units::ConvertToSysUnits(value, WBFL::Units::Measure::Inch); }

      // The problems of a row of #8 bars
      static std::vector<std::_tstring> Check(Float64 spacing, const CGirderRebarChecker::Concrete& concrete, IndexType nBars = 4)
      {
         CSplicedGirderData girder;
         CLongitudinalRebarData::RebarRow row;
         row.BarSize = WBFL::Materials::Rebar::Size::bs8;
         row.NumberOfBars = nBars;
         row.BarSpacing = spacing;
         girder.GetSegment(0)->LongitudinalRebarData.RebarRows.push_back(row);

         SuperstructureMember member(1);
         member.AddSegment(std::make_unique<PrismaticSegment>(SegmentLayout{ 50.0, 0.0, 0.0 }, Fixture::OneFlange(), Fixture::Concrete()));

         std::vector<std::_tstring> problems;
         CGirderRebarChecker(girder, member).Check([&](const CSegmentKey&) { return concrete; }, [](const CSegmentKey&) { return _T("Segment A"); }, [&](const CSegmentKey&, const std::_tstring& message) { problems.push_back(message); });
         return problems;
      }

      static void CheckProblem(LPCTSTR expected, Float64 spacing, const CGirderRebarChecker::Concrete& concrete)
      {
         const auto problems = Check(spacing, concrete);
         Assert::IsTrue(problems.size() == 1);
         Assert::IsTrue(problems.front().starts_with(_T("Segment A: Clearance between longitudinal bars in row 1 is less than ")));
         Assert::IsTrue(problems.front().find(expected) != std::_tstring::npos, problems.front().c_str());
      }

   public:
      TEST_METHOD(ClearDistance)
      {
         const CGirderRebarChecker::Concrete concrete{ pgsTypes::Normal, Inch(0.75), 0.0 };
         Assert::IsTrue(Check(Inch(2.01), concrete).empty());
         CheckProblem(_T("nominal diameter"), Inch(1.9), concrete);
         CheckProblem(_T("coarse aggregate"), Inch(2.2), { pgsTypes::Normal, Inch(1.0), 0.0 });
         Assert::IsTrue(Check(Inch(1.9), concrete, 1).empty()); // one bar doesn't have a spacing
      }

      TEST_METHOD(FiberLengthCountsForPciUhpcOnly)
      {
         CheckProblem(_T("fiber length"), Inch(2.2), { pgsTypes::PCI_UHPC, 0.0, Inch(1.5) });
         Assert::IsTrue(Check(Inch(2.2), { pgsTypes::Normal, 0.0, Inch(1.5) }).empty());
      }

      TEST_METHOD(NoBars)
      {
         Assert::IsTrue(Check(Inch(1.9), { pgsTypes::Normal, 0.0, 0.0 }, 0).empty());
      }
   };
}
