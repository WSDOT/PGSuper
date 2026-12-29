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

// Tests of the deck casting region of a diaphragm (BridgeAgent\\DeckCastingRegions.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <DeckCastingRegions.h>
#include <PsgLib/CastDeckActivity.h>
#include <PsgLib/TimelineEvent.h>
#include <PsgLib/TimelineManager.h>
#include <System/ExpectThrow.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(DeckCastingRegionsTests)
   {
      static void AddCastDeckEvent(CTimelineManager& timeline, CCastDeckActivity::CastingType type, const std::vector<CCastingRegion>& regions)
      {
         CTimelineEvent event;
         auto& activity = event.GetCastDeckActivity();
         activity.Enable();
         activity.SetCastingType(type);
         activity.SetCastingRegions(regions);
         EventIndexType eventIdx;
         timeline.AddTimelineEvent(event, true, &eventIdx);
      }

   public:
      // Double tees and other adjacent beams can be without a deck. The timeline doesn't have an event to cast one.
      TEST_METHOD(BridgeWithoutADeckHasNoRegion)
      {
         CTimelineManager timeline;
         Assert::IsFalse(FindDiaphragmCastingRegion(timeline, 1, 0).has_value());
      }

      TEST_METHOD(ContinuousCastingIsOneRegion)
      {
         CTimelineManager timeline;
         AddCastDeckEvent(timeline, CCastDeckActivity::Continuous, {});
         Assert::IsTrue(FindDiaphragmCastingRegion(timeline, 1, 0) == IndexType(0));
      }

      // Span 0, pier 1, span 1: the diaphragm at pier 1 is cast with the first region that has its pier or its span
      TEST_METHOD(StagedCastingHasTheRegionOfThePierOrTheSpan)
      {
         CTimelineManager timeline;
         AddCastDeckEvent(timeline, CCastDeckActivity::Staged, { CCastingRegion(2, 0), CCastingRegion(1, 3.0, 3.0, 1), CCastingRegion(0, 2) });
         Assert::IsTrue(FindDiaphragmCastingRegion(timeline, 1, 1) == IndexType(1), L"pier 1");
         Assert::IsTrue(FindDiaphragmCastingRegion(timeline, 3, 2) == IndexType(0), L"no region at pier 3, but one in span 2");
         WBFL::System::ExpectThrow<WBFL::System::XProgrammingError>([&] { FindDiaphragmCastingRegion(timeline, 9, 9); });
      }
   };
}
