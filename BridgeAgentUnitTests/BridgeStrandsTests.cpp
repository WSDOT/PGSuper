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

// Tests of the strands of the bridge and of trial designs (BridgeAgent\BridgeStrands.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <BridgeStrands.h>
#include <ThreeGirderBridge.h>
#include <System/ExpectThrow.h>
#include "StrandFixture.h"

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::GenericBridge;
namespace Fixture = GenericBridgeModelUnitTests::ThreeGirderBridge;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(BridgeStrandsTests)
   {
      const CSegmentKey m_Key{ 0, 0, 0 };
      const PrismaticSegment m_Segment{ SegmentLayout{ 50.0, 0.0, 0.0 }, Fixture::OneFlange(), Fixture::Concrete() };
      CBridgeStrands m_Strands;

      static PRESTRESSCONFIG Config(StrandIndexType nHarped)
      {
         PRESTRESSCONFIG config;
         config.SetStrandFill(pgsTypes::Straight, { 0 });
         config.SetStrandFill(pgsTypes::Harped, { nHarped });
         config.SetStrandFill(pgsTypes::Temporary, { 0 });
         return config;
      }

      Float64 GetElevation(const PRESTRESSCONFIG* pConfig) const
      {
         return m_Strands.Get(m_Key, pConfig)->GetPositions(pgsTypes::Harped, 0.0).front().Y();
      }

   public:
      TEST_METHOD_INITIALIZE(AddStrands)
      {
         m_Strands.Set(m_Key, std::make_shared<CSegmentStrands>(CreateHarpedStrands(m_Segment, { -1.0, -3.0, -3.0, -1.0 })));
      }

      TEST_METHOD(TrialDesignsDontChangeTheInput)
      {
         const auto config = Config(0);
         Assert::IsTrue(m_Strands.Get(m_Key, &config)->GetStrandCount(pgsTypes::Harped) == 0);
         Assert::IsTrue(m_Strands.Get(m_Key)->GetStrandCount(pgsTypes::Harped) == 2);
      }

      TEST_METHOD(TheLastTrialDesignIsRemembered)
      {
         auto config = Config(2);
         const auto first = m_Strands.Get(m_Key, &config);
         Assert::IsTrue(first == m_Strands.Get(m_Key, &config));
         config.SetStrandFill(pgsTypes::Harped, { 0 });
         Assert::IsTrue(first != m_Strands.Get(m_Key, &config));
      }

      // The comparison of configurations has a tolerance. The strands must not depend on what was asked before.
      TEST_METHOD(ASmallChangeIsAnotherTrialDesign)
      {
         auto config = Config(2);
         Assert::AreEqual(-1.0, GetElevation(&config), 1.0e-12);
         config.EndOffset[pgsTypes::metStart] = 1.0e-7;
         Assert::AreEqual(-1.0 + 1.0e-7, GetElevation(&config), 1.0e-12);
         config.HpOffset[pgsTypes::metStart] = 0.5;
         Assert::AreEqual(-2.5, m_Strands.Get(m_Key, &config)->GetPositions(pgsTypes::Harped, 20.0).front().Y(), 1.0e-9);
      }

      TEST_METHOD(StrandsWithoutGridsHaveNoTrialDesigns)
      {
         const auto inGrids = m_Strands.Get(m_Key);
         m_Strands.Set(m_Key, std::make_shared<CSegmentStrands>(m_Segment, inGrids->GetStrands(), inGrids->GetHarpingPoints()));
         const auto config = Config(0);
         Assert::IsTrue(m_Strands.Get(m_Key, &config) == m_Strands.Get(m_Key));
      }

      TEST_METHOD(StrandsMustExist)
      {
         WBFL::System::ExpectThrow<WBFL::System::XProgrammingError>([this] { m_Strands.Get(CSegmentKey(1, 0, 0)); });
         WBFL::System::ExpectThrow<WBFL::System::XProgrammingError>([this] { m_Strands.Set(m_Key, nullptr); });
         m_Strands.Clear();
         WBFL::System::ExpectThrow<WBFL::System::XProgrammingError>([this] { m_Strands.Get(m_Key); });
      }
   };
}
