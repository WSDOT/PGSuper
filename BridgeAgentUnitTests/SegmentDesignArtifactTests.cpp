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
#include <PgsExt/SegmentDesignArtifact.h>
#include <LRFD/BDSManager.h>
#include <LRFD/ConcreteUtil.h>
#include <LRFD/AutoVersion.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::LRFD;

namespace BridgeAgentUnitTests
{
   // The modulus of elasticity while designing must be the same as in the analysis of the finished design (CConcreteManager)
   TEST_CLASS(SegmentDesignArtifactTests)
   {
      BDSAutoVersion m_AutoVersion;

      static Float64 KSI(Float64 f) { return WBFL::Units::ConvertToSysUnits(f, WBFL::Units::Measure::KSI); }

      static pgsSegmentDesignArtifact CreateArtifact()
      {
         const Float64 density = WBFL::Units::ConvertToSysUnits(0.150, WBFL::Units::Measure::KipPerFeet3);
         WBFL::Materials::SimpleConcrete concrete(_T("Design Concrete"), KSI(5), density, density, KSI(4000), 0.0, 0.0);
         pgsSegmentDesignArtifact artifact(CSegmentKey(0, 0, 0));
         artifact.SetConcrete(concrete);
         artifact.SetEcCorrectionFactors(0.9, 1.0);
         artifact.SetReleaseStrength(KSI(6));
         artifact.SetConcreteStrength(KSI(8));
         return artifact;
      }

   public:
      TEST_METHOD(ComputedModulus_IncludesK1)
      {
         BDSManager::SetEdition(BDSManager::Edition::NinthEdition2020);
         BDSManager::SetUnits(BDSManager::Units::US);
         const auto artifact = CreateArtifact();
         // Ec = 120000 K1 w^2 f'c^0.33, LRFD 5.4.2.4-1
         const Float64 Eci = 120000 * 0.9 * 0.150 * 0.150 * pow(6.0, 0.33);
         const Float64 Ec  = 120000 * 0.9 * 0.150 * 0.150 * pow(8.0, 0.33);
         Assert::AreEqual(1.0, artifact.GetEci() / KSI(Eci), 0.001);
         Assert::AreEqual(1.0, artifact.GetEc() / KSI(Ec), 0.001);
         Assert::AreEqual(artifact.GetEc(), artifact.GetConcrete().GetE(), 1.0);

         const pgsSegmentDesignArtifact copy(artifact);
         Assert::AreEqual(artifact.GetEc(), copy.GetEc(), 1.0);
      }

      TEST_METHOD(ComputedModulus_BeforeThe2005Interims_DoesNotIncludeK1)
      {
         BDSManager::SetEdition(BDSManager::Edition::ThirdEdition2004);
         BDSManager::SetUnits(BDSManager::Units::US);
         const auto artifact = CreateArtifact();
         const Float64 density = artifact.GetConcrete().GetDensity();
         Assert::AreEqual(ConcreteUtil::ModE(WBFL::Materials::ConcreteType::Normal, KSI(8), density, false), artifact.GetEc(), 1.0);
      }

      TEST_METHOD(UserModulus_DoesNotIncludeK1)
      {
         BDSManager::SetEdition(BDSManager::Edition::NinthEdition2020);
         auto artifact = CreateArtifact();
         artifact.SetUserEc(KSI(5000));
         artifact.SetUserEci(KSI(4500));
         Assert::AreEqual(KSI(5000), artifact.GetEc(), 1.0);
         Assert::AreEqual(KSI(4500), artifact.GetEci(), 1.0);
      }
   };
}
