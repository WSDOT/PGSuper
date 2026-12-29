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

// Tests of the volume and surface area of a segment (BridgeAgent\SegmentQuantities.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <SegmentQuantities.h>
#include <ThreeGirderBridge.h>
#include <LRFD/StrandPool.h>
#include <System/ExpectThrow.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::GenericBridge;
namespace Fixture = GenericBridgeModelUnitTests::ThreeGirderBridge;

namespace BridgeAgentUnitTests
{
   TEST_CLASS(SegmentQuantitiesTests)
   {
      static constexpr Float64 Length = 50.0;

      static std::unique_ptr<SuperstructureMember> Girder(const GirderSection& section)
      {
         auto girder = std::make_unique<SuperstructureMember>(1);
         girder->AddSegment(std::make_unique<PrismaticSegment>(SegmentLayout{ Length, 0.0, 0.0 }, section, Fixture::Concrete()));
         return girder;
      }

      // How much a duct with an area of 0.01 pi takes out of the volume
      static Float64 GetVolumeOfDuct(const GirderSection& section)
      {
         using PsStrand = WBFL::Materials::PsStrand;
         const auto girder = Girder(section);
         const Float64 before = CSegmentQuantities(*girder, 0).GetVolumeAndSurfaceArea().Volume;
         auto strand = std::make_shared<PrestressingStrand>(*WBFL::LRFD::StrandPool::GetInstance()->GetStrand(PsStrand::Grade::Gr1860, PsStrand::Type::LowRelaxation, PsStrand::Coating::None, PsStrand::Size::D1524), 0);
         girder->AddTendon(std::make_shared<Tendon>(Tendon::Duct{ 0.2, 0.15, 0.18 }, strand, 19, Tendon::JackingEnd::Both));
         return before - CSegmentQuantities(*girder, 0).GetVolumeAndSurfaceArea().Volume;
      }

   public:
      TEST_METHOD(DuctsAreTakenOutOfAnIBeam)
      {
         Assert::AreEqual(0.01 * M_PI * Length, GetVolumeOfDuct(Fixture::OneFlange()), 1e-9);
      }

      // Kept as PGSuper has always done it, until it is decided if the ducts are taken out
      TEST_METHOD(DuctsStayInAUBeam)
      {
         WBFL::Geometry::UBeam beam;
         beam.SetD1(45); beam.SetD2(6); beam.SetD3(4); beam.SetD4(4); beam.SetD5(1); beam.SetD6(5); beam.SetD7(3); beam.SetT(8);
         beam.SetW1(50); beam.SetW2(120); beam.SetW3(4); beam.SetW4(2); beam.SetW5(5);
         Assert::AreEqual(0.0, GetVolumeOfDuct(UGirderSection(beam)), 1e-9);
      }

      TEST_METHOD(NoVoids)
      {
         const auto girder = Girder(Fixture::OneFlange());
         Assert::AreEqual(0.0, CSegmentQuantities(*girder, 0).GetVoidSurfaceArea());
      }

      TEST_METHOD(VoidOfABoxBeam)
      {
         WBFL::Geometry::BoxBeam beam;
         beam.SetW2(5); beam.SetW3(30); beam.SetH1(5); beam.SetH2(20); beam.SetH3(5); beam.SetH4(30);
         const auto girder = Girder(BoxBeamSection(beam));
         Assert::AreEqual(2 * (30.0 + 20.0) * Length, CSegmentQuantities(*girder, 0).GetVoidSurfaceArea(), 1e-9);
      }

      TEST_METHOD(VoidsOfAVoidedSlab)
      {
         WBFL::Geometry::VoidedSlab slab;
         slab.SetHeight(20); slab.SetWidth(50); slab.SetVoidDiameter(10); slab.SetVoidSpacing(15); slab.SetVoidCount(2);
         const auto girder = Girder(VoidedSlabSection(slab));
         const Float64 area = CSegmentQuantities(*girder, 0).GetVoidSurfaceArea();
         Assert::AreEqual(girder->GetSegment(0).GetVoidSurfaceArea(), area);
         Assert::AreEqual(2 * M_PI * 10 * Length, area, 0.01 * area); // the circles are polygons
      }
   };
}
