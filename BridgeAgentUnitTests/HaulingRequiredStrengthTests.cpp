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
#include <EAF/Broker.h>
#include <PgsExt/HaulingAnalysisArtifact.h>
#include <PgsExt/KdotHaulingAnalysisArtifact.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::Stability;

namespace BridgeAgentUnitTests
{
   // The required concrete strength for tension is for the limit that applies at each section, considering its reinforcement
   TEST_CLASS(HaulingRequiredStrengthTests)
   {
      static constexpr HaulingSlope Slope = HaulingSlope::Superelevation;

      static pgsPointOfInterest CreatePoi(Float64 X)
      {
         pgsPointOfInterest poi(CSegmentKey(0, 0, 0), X);
         poi.SetID((PoiIDType)X); // the artifacts are for locations that are in the bridge, so they have an ID
         return poi;
      }

      struct Section { Float64 WithoutRebar; Float64 WithRebar; bool bIsAdequateRebar; };
      static Float64 KDOT(const std::vector<Section>& sections)
      {
         pgsKdotHaulingAnalysisArtifact artifact;
         Float64 X = 0;
         for (const auto& section : sections)
         {
            pgsKdotHaulingStressAnalysisArtifact stresses;
            stresses.SetRequiredConcreteStrength(1.0, section.WithoutRebar, section.WithRebar, section.bIsAdequateRebar);
            artifact.AddHaulingStressAnalysisArtifact(CreatePoi(X), stresses);
            X += 1.0;
         }
         Assert::AreEqual(artifact.GetRequiredConcreteStrengthForTension(HaulingSlope::CrownSlope), artifact.GetRequiredConcreteStrengthForTension(Slope));
         return artifact.GetRequiredConcreteStrengthForTension(Slope);
      }

   public:
      TEST_METHOD(KDOT_LimitThatAppliesAtEachSection)
      {
         Assert::AreEqual(9.0, KDOT({ { 9.0, 4.0, false } }));
         Assert::AreEqual(4.0, KDOT({ { 9.0, 4.0, true } }));
         Assert::AreEqual(5.0, KDOT({ { 9.0, 4.0, true }, { 5.0, 2.0, false } })); // the section with less stress governs
         Assert::AreEqual(0.0, KDOT({}));
      }

      TEST_METHOD(KDOT_NoStrengthIsEnough)
      {
         Assert::AreEqual(4.0, KDOT({ { NO_AVAILABLE_CONCRETE_STRENGTH, 4.0, true } })); // the maximum doesn't apply with sufficient reinforcement
         Assert::AreEqual(Float64(NO_AVAILABLE_CONCRETE_STRENGTH), KDOT({ { NO_AVAILABLE_CONCRETE_STRENGTH, 4.0, false }, { 9.0, 6.0, true } }));
      }

      TEST_METHOD(OverallStrength_GreatestOfCompressionAndTension)
      {
         const auto get_strength = [](Float64 compression, Float64 tension)
         {
            pgsKdotHaulingStressAnalysisArtifact stresses;
            stresses.SetRequiredConcreteStrength(compression, tension, 1.0, false);
            pgsKdotHaulingAnalysisArtifact artifact;
            artifact.AddHaulingStressAnalysisArtifact(CreatePoi(0.0), stresses);
            return artifact.GetRequiredConcreteStrength();
         };
         Assert::AreEqual(5.0, get_strength(5.0, 4.0));
         Assert::AreEqual(6.0, get_strength(5.0, 6.0));
         Assert::AreEqual(Float64(NO_AVAILABLE_CONCRETE_STRENGTH), get_strength(5.0, NO_AVAILABLE_CONCRETE_STRENGTH)); // compression doesn't hide it
      }

      TEST_METHOD(WSDOT_LimitThatAppliesAtEachSection)
      {
         auto limit = std::make_shared<CCHaulingTensionStressLimit>();
         limit->Lambda = 1.0;
         limit->TensionCoefficient[+Slope] = 2.0;
         limit->TensionCoefficientWithRebar[+Slope] = 4.0;
         HaulingCriteria criteria;
         criteria.TensionStressLimit = limit;

         HaulingResults results;
         auto& section = results.vSectionResults.emplace_back();
         section.f[+Slope][0][0][0] = 4.0;
         auto& requirements = section.altTensionRequirements[+Slope][0][0];
         requirements.AsRequired = 1.0;
         const auto get_strength = [&]
         {
            pgsWsdotHaulingAnalysisArtifact artifact;
            artifact.SetHaulingCheckArtifact(HaulingCheckArtifact(results, criteria));
            return artifact.GetRequiredConcreteStrengthForTension(Slope);
         };
         requirements.bIsAdequateRebar = false;
         Assert::AreEqual(4.0, get_strength()); // 4 = 2*sqrt(4)
         requirements.bIsAdequateRebar = true;
         Assert::AreEqual(1.0, get_strength()); // 4 = 4*sqrt(1)
      }
   };
}
