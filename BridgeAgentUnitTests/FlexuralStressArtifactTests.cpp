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


#include "stdafx.h"
#include "CppUnitTest.h"
#include <PgsExt/FlexuralStressArtifact.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(FlexuralStressArtifactTests)
   {
      static constexpr Float64 Never = NO_AVAILABLE_CONCRETE_STRENGTH;

      static pgsFlexuralStressArtifact Create(pgsTypes::StressType type)
      {
         return pgsFlexuralStressArtifact(pgsPointOfInterest(CSegmentKey(0, 0, 0), 0.0), StressCheckTask(1, pgsTypes::ServiceI, type));
      }

   public:
      TEST_METHOD(RequiredStrength_GreatestOfTheApplicableLocations)
      {
         for (auto type : { pgsTypes::Tension, pgsTypes::Compression })
         {
            auto artifact = Create(type);
            Assert::AreEqual(0.0, artifact.GetRequiredBeamConcreteStrength()); // nothing applies
            artifact.IsApplicable(pgsTypes::TopGirder, true);
            artifact.SetRequiredConcreteStrength(type, pgsTypes::TopGirder, 5.0);
            Assert::AreEqual(5.0, artifact.GetRequiredBeamConcreteStrength()); // the bottom and the other stress type weren't calculated
            artifact.IsApplicable(pgsTypes::BottomGirder, true);
            artifact.SetRequiredConcreteStrength(type, pgsTypes::BottomGirder, 6.0);
            Assert::AreEqual(6.0, artifact.GetRequiredBeamConcreteStrength());
            Assert::AreEqual(0.0, artifact.GetRequiredDeckConcreteStrength());
         }
      }

      TEST_METHOD(RequiredStrength_NoStrengthIsEnoughAtOneLocation)
      {
         auto artifact = Create(pgsTypes::Tension);
         for (auto location : { pgsTypes::TopGirder, pgsTypes::BottomGirder, pgsTypes::TopDeck, pgsTypes::BottomDeck }) artifact.IsApplicable(location, true);
         artifact.SetRequiredConcreteStrength(pgsTypes::Tension, pgsTypes::TopGirder, 5.0);
         artifact.SetRequiredConcreteStrength(pgsTypes::Tension, pgsTypes::BottomGirder, Never);
         Assert::AreEqual(Never, artifact.GetRequiredBeamConcreteStrength());
         artifact.SetRequiredConcreteStrength(pgsTypes::Tension, pgsTypes::TopDeck, Never);
         artifact.SetRequiredConcreteStrength(pgsTypes::Tension, pgsTypes::BottomDeck, 5.0);
         Assert::AreEqual(Never, artifact.GetRequiredDeckConcreteStrength());
      }
   };
}
