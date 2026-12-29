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

// Tests of the section properties of a girder (BridgeAgent\GirderSectionCalculator.h)

#include "stdafx.h"
#include "CppUnitTest.h"
#include <GirderSectionCalculator.h>
#include <BondedReinforcementProvider.h>
#include <GenericBridgeModel/Bridge.h>
#include <ThreeGirderBridge.h>
#include <System/ExpectThrow.h>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace WBFL::GenericBridge;
namespace Fixture = GenericBridgeModelUnitTests::ThreeGirderBridge;

namespace BridgeAgentUnitTests
{
   // The girder is 2 wide and 4 deep with E = 10. The deck is 6 wide and 1 thick with E = 5.
   TEST_CLASS(GirderSectionCalculatorTests)
   {
      using ComponentType = WBFL::Geometry::SectionComponent::ComponentType;
      using Calculator = CGirderSectionCalculator;

      static WBFL::Geometry::Polygon Rectangle(Float64 left, Float64 bottom, Float64 width, Float64 height)
      {
         WBFL::Geometry::Polygon shape;
         shape.AddPoints({ { left, bottom }, { left, bottom + height }, { left + width, bottom + height }, { left + width, bottom } });
         return shape;
      }

      static SectProp Section(bool hasSteel)
      {
         auto section = std::make_shared<WBFL::Geometry::Section>();
         section->AddComponent(Rectangle(-1.0, -4.0, 2.0, 4.0), 10.0, 1.0, 0.0, 0.0, ComponentType::Structural);
         section->AddComponent(Rectangle(-3.0, 0.0, 6.0, 1.0), 5.0, 1.0, 0.0, 0.0, ComponentType::Structural);
         section->AddComponent(Rectangle(-3.0, 1.0, 6.0, 1.0), 5.0, 1.0, 0.0, 0.0, ComponentType::Nonstructural);
         if (hasSteel) section->AddComponent(Rectangle(-0.1, -3.5, 0.2, 0.5), 100.0, 1.0, 10.0, 1.0, ComponentType::Structural);
         SectProp props;
         props.Section = section;
         props.GirderShapeIndex = 0;
         props.SlabShapeIndex = 1;
         props.ElasticProps = section->GetElasticProperties();
         props.ShapeProps = props.ElasticProps.TransformProperties(10.0);
         props.YtopGirder = -props.ShapeProps.GetCentroid().Y();
         return props;
      }

   public:
      TEST_METHOD(ShapeHasHolesForEverythingInTheGirder)
      {
         auto props = Section(true);
         Assert::AreEqual(8.0 + 6.0 - 6.0 - 0.1, Calculator::CreateShape(props)->GetProperties().GetArea(), 1.0e-9);
         props.Section = nullptr;
         Assert::IsTrue(Calculator::CreateShape(props) == nullptr);
      }

      TEST_METHOD(PropertiesForAnotherModulusOfElasticity)
      {
         const auto props = Section(true);
         Assert::AreEqual(8.0 + 0.1 * 9 + 3.0, props.ShapeProps.GetArea(), 1.0e-9);
         // the steel is still in the girder: it takes the place of concrete with the new modulus
         Assert::AreEqual(8.0 + 0.1 * 19 + 6.0, Calculator::CalculateProperties(props, 5.0).GetArea(), 1.0e-9);
         Assert::AreEqual(8.0 + 0.1 * 9 + 3.0, props.ShapeProps.GetArea(), 1.0e-9);
      }

      TEST_METHOD(FirstMomentIsOnTheFarSideOfTheCentroid)
      {
         const auto props = Section(false);
         const Float64 centroid = (8 * -2.0 + 3 * 0.5) / 11;
         Assert::AreEqual(-centroid, props.YtopGirder, 1.0e-9);
         Assert::AreEqual(3 * (0.5 - centroid), Calculator::CalculateFirstMoment(props, 0.0), 1.0e-9);
         Assert::AreEqual(2 * (centroid + 3.5), Calculator::CalculateFirstMoment(props, -3.0), 1.0e-9);
         Assert::AreEqual(0.0, Calculator::CalculateFirstMoment(props, 5.0), 1.0e-9);
      }

      // Both flanges are 2 wide and 1 thick, the web is 0.5 wide and 2 high
      TEST_METHOD(PropertiesOfTheGirderAlone)
      {
         const auto bridge = Fixture::CreateBridge(Fixture::OneFlange(), -14.0, 0.5, Fixture::LevelRoadway);
         const Calculator calculator(*bridge, std::make_shared<WBFL::GenericBridgeTools::LimitedFlangeWidthRule>());
         const Calculator::Cut cut{ 1, { 0, 25.0 }, SectionBias::Left, WBFL::GenericBridgeTools::SectionCoordinates::Bridge };
         Calculator::GirderInput input{ 0, pgsTypes::sptGrossNoncomposite, {}, 2.0, 0.5, true };
         const auto props = calculator.CreateGirderProperties(cut, input);
         Assert::AreEqual(5.0 / 2, props.ShapeProps.GetArea(), 1.0e-9); // the modulus of elasticity is 1
         Assert::AreEqual(2.0, props.YtopGirder, 1.0e-9);
         Assert::AreEqual(15.0, props.Perimeter, 1.0e-9);
         Assert::AreEqual(0.0, props.Section->GetComponent(0).GetShape().GetBoundingBox().Top(), 1.0e-9);
         Assert::IsTrue(props.SlabShapeIndex == INVALID_INDEX);
         Assert::AreEqual((2 + 0.5 * 1.25) / 2, props.AcBottomHalf, 1.0e-9);
         Assert::AreEqual(5 - (2 + 0.5 * 1.25) / 2, props.AcTopHalf, 1.0e-9);

         input.TopHalfIsGirderOnly = false;
         Assert::AreEqual((5 - (2 + 0.5 * 1.25)) / 2, calculator.CreateGirderProperties(cut, input).AcTopHalf, 1.0e-9);
         input.Type = pgsTypes::sptNetDeck;
         WBFL::System::ExpectThrow<WBFL::System::XProgrammingError>([&] { calculator.CreateGirderProperties(cut, input); });
      }

      // Regression model DeckBulbTee-TxAT\\Two_Span_Continuous: the section at a pier is for equivalent deck concrete, but the bridge doesn't have
      // a deck. Dividing by zero made the cracking moment "not a number" and lowered the rating factor from 1.65 to 1.52.
      TEST_METHOD(ThereAreNoPropertiesWithoutAModulusOfElasticity)
      {
         const auto properties = CGirderSectionCalculator::CalculateProperties(Section(true), 0.0);
         Assert::AreEqual(0.0, properties.GetArea());
         Assert::AreEqual(0.0, properties.GetIxx());
         Assert::AreEqual(0.0, properties.GetYtop());
         Assert::AreEqual(0.0, properties.GetYbottom());
      }

      TEST_METHOD(StabilityAnalysisGetsTheSectionOfTheSegment)
      {
         std::shared_ptr<const Bridge> bridge = Fixture::CreateBridge(Fixture::OneFlange(), -14.0, 0.5, Fixture::LevelRoadway);
         const CBondedReinforcementProvider provider(bridge, 1, 1);
         Assert::AreEqual(5.0, provider.GetGirderShape(10.0)->GetProperties().GetArea(), 1.0e-9);
         Assert::IsTrue(provider.GetRebarSection(10.0).empty());
         WBFL::System::ExpectThrow<WBFL::System::XProgrammingError>([] { CBondedReinforcementProvider(nullptr, 0, 0); });
      }
   };
}
