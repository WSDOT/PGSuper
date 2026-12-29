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

// Tests of the exterior webs of girders (BridgeAgent\\ExteriorWebs.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <ExteriorWebs.h>
#include <GenericBridgeModel/BoxSections.h>
#include <GenericBridgeModel/VoidedSlabSections.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::GenericBridge;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(ExteriorWebsTests)
   {
      static VoidedSlabSection Slab(IndexType nVoids)
      {
         WBFL::Geometry::VoidedSlab slab;
         slab.SetHeight(20); slab.SetWidth(50); slab.SetVoidDiameter(10); slab.SetVoidSpacing(15); slab.SetVoidCount(nVoids);
         return VoidedSlabSection(slab);
      }

      static void CheckFaces(const GirderSection& section, Float64 expected)
      {
         for (const auto side : { pgsTypes::stLeft, pgsTypes::stRight })
         {
            Assert::AreEqual(expected, GetExteriorWebFaceDistance(section, side), 1e-9);
         }
      }

   public:
      // Regression model Reg030: diaphragms between voided slabs
      TEST_METHOD(FacesOfAVoidedSlabAreItsSides) { CheckFaces(Slab(2), 25.0); }

      // Regression model Reg032: diaphragms between solid slabs
      TEST_METHOD(FacesOfASolidSlabAreItsSides) { CheckFaces(Slab(0), 25.0); }

      TEST_METHOD(LastWebIsOnTheRight)
      {
         const BoxBeamSection section{ WBFL::Geometry::BoxBeam() }; // two webs
         Assert::IsTrue(GetExteriorWebIndex(section, pgsTypes::stLeft) == 0);
         Assert::IsTrue(GetExteriorWebIndex(section, pgsTypes::stRight) == 1);
      }
   };
}
