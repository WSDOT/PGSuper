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

// Tests of the bars and strand materials of a girder (BridgeAgent\GirderReinforcementBuilder.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <GirderReinforcementBuilder.h>
#include <GenericBridgeModel/GirderRebarRow.h>
#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/GirderGroupData.h>
#include <PsgLib/PrecastSegmentData.h>
#include <PsgLib/SplicedGirderData.h>
#include <PsgLib/TimelineEvent.h>
#include <PsgLib/TimelineManager.h>
#include <LRFD/StrandPool.h>
#include <ThreeGirderBridge.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::GenericBridge;
namespace Fixture = GenericBridgeModelUnitTests::ThreeGirderBridge;

namespace BridgeAgentUnitTests
{
   // One segment, 50 long and 4 deep
   TEST_CLASS(GirderReinforcementBuilderTests)
   {
      CBridgeDescription2 m_Bridge;
      SuperstructureMember m_Member{ 0 };

      CSplicedGirderData& GetGirder() { return *m_Bridge.GetGirderGroup(GroupIndexType(0))->GetGirder(0); }
      CPrecastSegmentData& GetSegment() { return *GetGirder().GetSegment(0); }

      SegmentReinforcement Create()
      {
         return CGirderReinforcementBuilder(GetGirder(), m_Member).CreateReinforcement(0, { 1, 2, 3, 5, 7, INVALID_INDEX });
      }

      void AddRow(pgsTypes::FaceType face, WBFL::Materials::Rebar::Size size = WBFL::Materials::Rebar::Size::bs8)
      {
         CLongitudinalRebarData::RebarRow row;
         row.Face = face;
         row.BarSize = size;
         row.NumberOfBars = 4;
         row.BarSpacing = 0.1;
         row.Cover = 0.25;
         row.bExtendedLeft = true;
         GetSegment().LongitudinalRebarData.RebarRows.push_back(row);
      }

   public:
      TEST_METHOD_INITIALIZE(CreateGirder)
      {
         m_Bridge.CreateFirstSpan(nullptr, nullptr, nullptr, INVALID_INDEX);
         using Strand = WBFL::Materials::PsStrand;
         const auto* pStrand = WBFL::LRFD::StrandPool::GetInstance()->GetStrand(Strand::Grade::Gr1860, Strand::Type::LowRelaxation, Strand::Coating::None, Strand::Size::D1524);
         for (const auto type : { pgsTypes::Straight, pgsTypes::Harped, pgsTypes::Temporary }) GetSegment().Strands.SetStrandMaterial(type, pStrand);
         m_Member.AddSegment(std::make_unique<PrismaticSegment>(SegmentLayout{ 50.0, 0.0, 0.0 }, Fixture::OneFlange(), Fixture::Concrete()));
      }

      TEST_METHOD(TemporaryStrandsAreStressedAsTheyAreUsed)
      {
         const auto get_interval = [this](pgsTypes::TTSUsage usage)
         {
            GetSegment().Strands.SetTemporaryStrandUsage(usage);
            return Create().StrandMaterials[pgsTypes::Temporary]->GetInstallationStage();
         };
         Assert::IsTrue(get_interval(pgsTypes::ttsPretensioned) == 1);
         Assert::IsTrue(get_interval(pgsTypes::ttsPTBeforeLifting) == 3);
         Assert::IsTrue(get_interval(pgsTypes::ttsPTAfterLifting) == 4);
         Assert::IsTrue(get_interval(pgsTypes::ttsPTBeforeShipping) == 5);
         Assert::IsTrue(Create().StrandMaterials[pgsTypes::Straight]->GetInstallationStage() == 1);
      }

      TEST_METHOD(BarsAtBothFaces)
      {
         AddRow(pgsTypes::TopFace);
         AddRow(pgsTypes::BottomFace);
         AddRow(pgsTypes::TopFace, WBFL::Materials::Rebar::Size::bsNone); // no bars
         const auto rebar = Create().Rebar;
         Assert::IsTrue(rebar.GetRows().size() == 2);
         const auto& top = *rebar.GetRows()[0];
         const Float64 distance = 0.25 + top.GetBars().Rebar->GetNominalDiameter() / 2;
         Assert::AreEqual(-distance, top.GetAnchorPoint(10.0).Y(), 1.0e-9);
         Assert::AreEqual(distance - 4.0, rebar.GetRows()[1]->GetAnchorPoint(10.0).Y(), 1.0e-9);
         Assert::IsTrue(top.GetBars().Count == 4);
         Assert::AreEqual(0.1, top.GetBars().Spacing);
         Assert::IsTrue(top.GetBars().Rebar->GetInstallationStage() == 2);
         Assert::IsTrue(top.GetBars().LeftHook == HookType::Hook90); // the bars extend out of the left end
         Assert::IsTrue(top.GetBars().RightHook == HookType::None);
      }

      // The depth changes between 10 and 20, and between 35 and 45
      TEST_METHOD(BottomBarsAreBentWhereTheDepthChanges)
      {
         AddRow(pgsTypes::TopFace);
         AddRow(pgsTypes::BottomFace);
         auto& segment = GetSegment();
         segment.SetVariationType(pgsTypes::svtDoubleLinear);
         segment.SetVariationParameters(pgsTypes::sztLeftPrismatic, 10.0, 4.0, 0.5);
         segment.SetVariationParameters(pgsTypes::sztLeftTapered, 10.0, 4.0, 0.5);
         segment.SetVariationParameters(pgsTypes::sztRightTapered, 10.0, 4.0, 0.5);
         segment.SetVariationParameters(pgsTypes::sztRightPrismatic, 5.0, 4.0, 0.5);
         const auto rebar = Create().Rebar;
         const auto& rows = rebar.GetRows();
         Assert::IsTrue(rows.size() == 6); // the top row is one piece
         const std::array<Float64, 6> ends{ 0.0, 10.0, 20.0, 35.0, 45.0, 50.0 };
         for (size_t i = 0; i < 5; i++)
         {
            Assert::AreEqual(ends[i], rows[i + 1]->GetStart(), 1.0e-9);
            Assert::AreEqual(ends[i + 1], rows[i + 1]->GetEnd(), 1.0e-9);
            Assert::IsTrue(rows[i + 1]->GetBars().LeftHook == (i == 0 ? HookType::Hook90 : HookType::None));
         }

         segment.SetVariationType(pgsTypes::svtLinear);
         const auto linear = Create().Rebar;
         Assert::IsTrue(linear.GetRows().size() == 4);
         Assert::AreEqual(45.0, linear.GetRows()[3]->GetStart(), 1.0e-9);
      }

      TEST_METHOD(ASegmentWithoutAClosureJointHasNoBarsThere)
      {
         Assert::IsTrue(Create().ClosureJointRebar.GetRows().empty());
      }
   };
}
