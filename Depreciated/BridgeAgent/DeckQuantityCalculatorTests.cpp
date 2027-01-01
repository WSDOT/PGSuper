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

// Tests of the volume and surface area of the deck (BridgeAgent\DeckQuantityCalculator.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <DeckQuantityCalculator.h>
#include <ThreeGirderBridge.h>
#include <System/ExpectThrow.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
namespace Fixture = GenericBridgeModelUnitTests::ThreeGirderBridge;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(DeckQuantityCalculatorTests)
   {
   public:
      // The deck is 28 wide, 0.5 thick and 100 long, without a haunch. Kept as PGSuper has always done it.
      TEST_METHOD(TheLastPartOfEverySpanIsLeftOut)
      {
         const auto bridge = Fixture::CreateBridge(Fixture::OneFlange(), -14.0, 0.5, Fixture::LevelRoadway);
         auto deck = std::make_shared<WBFL::GenericBridge::CastSlab>(0.5);
         for (const auto side : { WBFL::GenericBridge::BridgeSide::Left, WBFL::GenericBridge::BridgeSide::Right }) deck->SetOverhang(side, { 0.5 }); // the same depth as the slab
         bridge->SetDeck(deck);
         const CDeckQuantityCalculator calculator(*bridge);
         Assert::AreEqual(0.9 * 28 * 0.5 * 100, calculator.GetQuantities(10).Volume, 1e-6);
         Assert::AreEqual(0.75 * 28 * 0.5 * 100, calculator.GetQuantities(4).Volume, 1e-6);
         Assert::AreEqual(0.9 * 2 * 28.5 * 100, calculator.GetQuantities(10).SurfaceArea, 1e-6);
      }

      TEST_METHOD(NoDeck)
      {
         const auto bridge = Fixture::CreateBridge(Fixture::OneFlange());
         bridge->SetDeck(nullptr);
         Assert::AreEqual(0.0, CDeckQuantityCalculator(*bridge).GetQuantities(10).Volume);
      }

      TEST_METHOD(AtLeastOneSection)
      {
         const auto bridge = Fixture::CreateBridge(Fixture::OneFlange());
         WBFL::System::ExpectThrow<WBFL::System::XProgrammingError>([&] { CDeckQuantityCalculator(*bridge).GetQuantities(0); });
      }
   };
}
