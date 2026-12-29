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

// Tests of the pier of the bridge model (BridgeAgent\PierBuilder.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <PierBuilder.h>
#include <PsgLib/PierData2.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::GenericBridge;

namespace BridgeAgentUnitTests
{
   // Two columns, 10 apart. The first is 5 to the left of the alignment. The cross beam extends 2 past it, and 3 past the other one.
   // The top of the lower cross beam is at elevation 98: the deck is at 100, 0.5 thick, and the upper cross beam is 1.5 high.
   TEST_CLASS(PierBuilderTests)
   {
      static void SetPier(CPierData2& pier)
      {
         pier.SetPierModelType(pgsTypes::pmtPhysical);
         pier.SetPierLayoutType(pgsTypes::pltCommon);
         pier.SetColumnCount(2);
         pier.SetColumnSpacing(0, 10.0);
         pier.SetTransverseOffset(0, -5.0, pgsTypes::omtAlignment);
         pier.SetXBeamWidth(2.5);
         pier.SetXBeamOverhangs(2.0, 3.0);
         pier.SetXBeamDimensions(pgsTypes::stLeft, 2.0, 1.0, 1.5, 0.5);
         pier.SetXBeamDimensions(pgsTypes::stRight, 1.5, 1.5, 2.0, 0.25);
         for (ColumnIndexType i = 0; i < 2; i++)
         {
            auto column = pier.GetColumnData(i);
            column.SetColumnHeight(i == 0 ? 6.0 : 80.0, i == 0 ? CColumnData::chtHeight : CColumnData::chtBottomElevation);
            pier.SetColumnData(i, column);
         }
      }

      static std::shared_ptr<const Pier> CreatePier(const CPierData2& pier, pgsTypes::PierType type = pgsTypes::pctContinuous)
      {
         const CPierBuilder::Superstructure superstructure{ type, 0.0, { -20.0, 20.0 }, { { -20.0, 100.0 }, { 20.0, 100.0 } }, 0.5, 1.5, 1.25, 1.5 };
         return CPierBuilder(pier, superstructure).CreatePier();
      }

      // X is from the top left corner of the lower cross beam
      static Float64 GetDepth(const Pier& pier, Float64 X)
      {
         return pier.GetCrossBeamGeometry().GetDepth(X - 0.5, CrossBeamParts::Lower); // it measures from the bottom left corner
      }

   public:
      TEST_METHOD(TypeOfThePier)
      {
         CPierData2 pier;
         SetPier(pier);
         Assert::IsTrue(CreatePier(pier, pgsTypes::pctContinuous)->GetType() == PierType::Continuous);
         Assert::IsTrue(CreatePier(pier, pgsTypes::pctIntegral)->GetType() == PierType::Integral);
         Assert::IsTrue(CreatePier(pier, pgsTypes::pctExpansion)->GetType() == PierType::Expansion);
      }

      TEST_METHOD(ColumnsAreLocatedFromTheAlignment)
      {
         CPierData2 pier;
         SetPier(pier);
         Assert::AreEqual(-5.0, CreatePier(pier)->GetColumnLayout().GetLayout().GetOffset(0), 1.0e-9);
         pier.SetTransverseOffset(1, 4.0, pgsTypes::omtBridge); // the bridge line is at 1.5
         Assert::AreEqual(-4.5, CreatePier(pier)->GetColumnLayout().GetLayout().GetOffset(0), 1.0e-9);
      }

      TEST_METHOD(ColumnsHaveAHeightOrABaseElevation)
      {
         CPierData2 pier;
         SetPier(pier);
         const auto model = CreatePier(pier);
         Assert::AreEqual(6.0, model->GetColumnHeight(0), 1.0e-9);
         Assert::AreEqual(95.0, model->GetTopOfColumnElevation(0), 1.0e-9); // the cross beam is 3 deep there
         Assert::AreEqual(80.0, model->GetBaseOfColumnElevation(1), 1.0e-9);
      }

      TEST_METHOD(SlopedAndTaperedEnds)
      {
         CPierData2 pier;
         SetPier(pier);
         const auto model = CreatePier(pier);
         const auto& dimensions = model->GetCrossBeam().GetDimensions();
         Assert::AreEqual(1.5, dimensions.UpperHeight);
         Assert::AreEqual(1.25, dimensions.UpperWidth);
         Assert::AreEqual(2.5, dimensions.LowerWidth);
         Assert::AreEqual(0.5, dimensions.EndTaper.Left);
         Assert::AreEqual(0.25, dimensions.EndTaper.Right);
         Assert::AreEqual(2.0, dimensions.EndHeight.Left);
         Assert::AreEqual(1.5, dimensions.EndHeight.Right);
         Assert::AreEqual(3.0, GetDepth(*model, 7.0), 1.0e-9);
         Assert::AreEqual(2.5, GetDepth(*model, 1.0), 1.0e-9); // half way up the slope, from 0.5 to 1.5
         Assert::AreEqual(3.0, GetDepth(*model, 13.0), 1.0e-9); // where the slope of the right end starts
      }

      TEST_METHOD(ScallopedCrossBeamHasItsDepthsAtTheColumns)
      {
         CPierData2 pier;
         SetPier(pier);
         pier.SetPierLayoutType(pgsTypes::pltScalloped);
         pier.SetColumnScallopDepth(0, 2.5);
         pier.SetColumnScallopDepth(1, 2.25);
         pier.SetColumnScallopRadius(0, 50.0);
         pier.SetXBeamOverhangRadius(pgsTypes::stLeft, 40.0);
         pier.SetXBeamOverhangRadius(pgsTypes::stRight, 30.0);
         const auto model = CreatePier(pier);
         Assert::AreEqual(2.5, GetDepth(*model, 2.0), 1.0e-6);
         Assert::AreEqual(2.25, GetDepth(*model, 12.0), 1.0e-6);
         // the arc rises between the columns, by about 10^2/(8*50) in the middle
         Assert::AreEqual(2.375 - 0.25, GetDepth(*model, 7.0), 0.002);
      }

      TEST_METHOD(CrossBeamThroughPoints)
      {
         CPierData2 pier;
         SetPier(pier);
         pier.SetPierLayoutType(pgsTypes::pltUserDefined);
         pier.SetPierPointCount(1);
         const auto create = [&](CPierPointData::TransitionType type)
         {
            CPierPointData point;
            point.SetTransition(type, 50.0);
            point.Set_X(6.5); // from the bottom left corner, which is at 0.5
            point.Set_Y(4.0);
            pier.SetPierPointData(0, point);
            return CreatePier(pier);
         };
         const auto straight = create(CPierPointData::ttStraight);
         Assert::AreEqual(4.0, GetDepth(*straight, 7.0), 1.0e-6);
         Assert::AreEqual(3.0, GetDepth(*straight, 3.75), 1.0e-6); // half way from the corner

         // the line to the point is an arc, which is 6.8^2/(8*50) away from the straight line
         const Float64 up = GetDepth(*create(CPierPointData::ttArcUpward), 3.75) - 3.0;
         const Float64 down = GetDepth(*create(CPierPointData::ttArcDownward), 3.75) - 3.0;
         Assert::AreEqual(0.11, fabs(up), 0.02);
         Assert::AreEqual(0.11, fabs(down), 0.02);
         Assert::IsTrue(up * down < 0.0);
      }
   };
}
