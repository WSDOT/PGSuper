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
#include "GirderSectionCalculator.h"
#include <GeomModel/CompositeShape.h>

namespace Native = WBFL::GenericBridge; // the classes of the COM library have the same names
namespace Tools = WBFL::GenericBridgeTools;
using Side = WBFL::Geometry::Line2d::Side;

namespace
{
   Tools::SectionProperties GetSteel(pgsTypes::SectionPropertyType type)
   {
      switch (type)
      {
      case pgsTypes::sptTransformed:
      case pgsTypes::sptTransformedNoncomposite: return Tools::SectionProperties::Transformed;
      case pgsTypes::sptNetGirder: return Tools::SectionProperties::Net;
      default: return Tools::SectionProperties::Gross;
      }
   }

   bool HasDeck(pgsTypes::SectionPropertyType type)
   {
      return type == pgsTypes::sptGross || type == pgsTypes::sptTransformed;
   }

   WBFL::Geometry::Line2d CreateLevelLine(Float64 Y)
   {
      return WBFL::Geometry::Line2d(WBFL::Geometry::Point2d(0.0, Y), WBFL::Geometry::Point2d(1.0, Y));
   }

   // The properties for equivalent concrete with the modulus E. There are none if E is zero. That is the case at piers of bridges without a deck:
   // a section in the diaphragm is for equivalent deck concrete. The cracking moment is zero there, so the minimum reinforcement
   // requirement doesn't reduce the capacity for negative moment at the pier.
   WBFL::Geometry::ShapeProperties Transform(const WBFL::Geometry::ElasticProperties& properties, Float64 E)
   {
      return 0.0 < E ? properties.TransformProperties(E) : WBFL::Geometry::ShapeProperties();
   }

   Float64 CalculateHeight(const WBFL::Geometry::ShapeProperties& properties)
   {
      return properties.GetYtop() + properties.GetYbottom();
   }
}

CGirderSectionCalculator::CGirderSectionCalculator(const Native::Bridge& bridge, std::shared_ptr<const Tools::FlangeWidthRule> rule) :
   m_CutTool(bridge, std::move(rule))
{
}

WBFL::Geometry::Point2d CGirderSectionCalculator::GetTopCenter(const Native::GirderSection& girder)
{
   return { girder.GetWorkPoint().X(), girder.GetShape().GetBoundingBox().Top() };
}

const Tools::SectionCutTool& CGirderSectionCalculator::GetCutTool() const
{
   return m_CutTool;
}

SectProp CGirderSectionCalculator::CreateGirderProperties(const Cut& cut, const GirderInput& input) const
{
   PRECONDITION(cut.Coordinates == Tools::SectionCoordinates::Bridge);
   PRECONDITION(input.Type != pgsTypes::sptNetDeck);
   const auto& cuts = m_CutTool.GetGirderSections();
   const auto steel = GetSteel(input.Type);
   auto composite = HasDeck(input.Type) ? cuts.CreateCompositeSection(cut, input.Stage, steel, input.Deck)
                                        : Tools::GirderSectionModel::CompositeSection{ cuts.CreateGirderSection(cut, input.Stage, steel), std::nullopt };

   SectProp props;
   props.GirderShapeIndex = 0;
   props.SlabShapeIndex = composite.SlabIndex.value_or(INVALID_INDEX);

   // move the section, so that the top center of the girder is at the origin
   auto section = std::make_shared<WBFL::Geometry::Section>(std::move(composite.Section));
   std::shared_ptr<Native::GirderSection> girder = cuts.CreateGirder(cut, input.Stage);
   const auto topCenter = girder ? GetTopCenter(*girder)
      : WBFL::Geometry::Point2d(cuts.CreateGirder(cut)->GetWorkPoint().X(), std::as_const(*section).GetComponent(0).GetShape().GetBoundingBox().Top()); // the top is clipped off
   props.dx = topCenter.X();
   props.dy = topCenter.Y();
   section->Offset(-props.dx, -props.dy);
   if (girder) girder->Offset(-props.dx, -props.dy);
   props.Girder = girder;
   props.Section = section;

   const auto& girderShape = std::as_const(*section).GetComponent(0).GetShape();
   const auto girderProperties = girderShape.GetProperties();
   props.Perimeter = girderShape.GetPerimeter();
   props.ElasticProps = section->GetElasticProperties();
   props.ShapeProps = Transform(props.ElasticProps, input.E);
   props.YtopGirder = (girder ? girder->GetNominalHeight() : CalculateHeight(girderProperties)) - props.ShapeProps.GetYbottom();

   if (props.SlabShapeIndex != INVALID_INDEX)
   {
      const auto& slab = std::as_const(*section).GetComponent(props.SlabShapeIndex);
      const auto slabProperties = slab.GetShape().GetProperties();
      props.Qslab = slab.GetForegroundModE() * slabProperties.GetArea() / input.E * (slabProperties.GetCentroid().Y() - props.ShapeProps.GetCentroid().Y());
   }

   // the parts below and above the half depth of the section, for LRFD Fig 5.7.3.4.2-3 (pre2017: 5.8.3.4.2-3)
   const Float64 height = girder ? girder->GetNominalHeight() : CalculateHeight(props.ShapeProps);
   const Float64 halfDepth = (height + input.DeckDepth) / 2;
   const auto bottomHalf = section->CreateClippedSection(CreateLevelLine(input.DeckDepth - halfDepth), Side::Left);
   props.AcBottomHalf = bottomHalf ? Transform(bottomHalf->GetElasticProperties(), input.E).GetArea() : 0.0;
   props.AcTopHalf = (input.TopHalfIsGirderOnly ? girderProperties.GetArea() : props.ShapeProps.GetArea()) - props.AcBottomHalf;
   return props;
}

SectProp CGirderSectionCalculator::CreateDeckProperties(const Cut& cut, StageIndexType stageIdx, const DeckOptions& options, Float64 E) const
{
   SectProp props;
   const auto section = m_CutTool.GetGirderSections().CreateDeckSection(cut, stageIdx, Tools::SectionProperties::Net, options);
   if (!section) return props;
   props.Section = std::make_shared<WBFL::Geometry::Section>(*section);
   props.SlabShapeIndex = 0;
   props.ElasticProps = section->GetElasticProperties();
   props.ShapeProps = Transform(props.ElasticProps, E);
   return props;
}

WBFL::Geometry::ShapeProperties CGirderSectionCalculator::CalculateProperties(const SectProp& properties, Float64 Egirder)
{
   PRECONDITION(properties.Section != nullptr);
   auto section = *properties.Section;
   if (0 < section.GetComponentCount())
   {
      auto& girder = section.GetComponent(0);
      const Float64 E = girder.GetForegroundModE();
      girder.SetForegroundModE(Egirder);
      for (IndexType i = 1; i < section.GetComponentCount(); i++)
      {
         auto& component = section.GetComponent(i);
         if (IsEqual(E, component.GetBackgroundModE())) component.SetBackgroundModE(Egirder); // it is in the girder
      }
   }
   return Transform(section.GetElasticProperties(), Egirder);
}

std::unique_ptr<WBFL::Geometry::Shape> CGirderSectionCalculator::CreateShape(const SectProp& properties)
{
   if (properties.Section == nullptr) return nullptr;
   using ShapeType = WBFL::Geometry::CompositeShape::ShapeType;
   auto shape = std::make_unique<WBFL::Geometry::CompositeShape>();
   for (IndexType i = 0; i < properties.Section->GetComponentCount(); i++)
   {
      const bool isSolid = i == properties.GirderShapeIndex || i == properties.SlabShapeIndex;
      shape->AddShape(properties.Section->GetComponent(i).GetShape(), isSolid ? ShapeType::Solid : ShapeType::Void);
   }
   return shape;
}

Float64 CGirderSectionCalculator::CalculateFirstMoment(const SectProp& properties, Float64 Y)
{
   PRECONDITION(properties.Section != nullptr);
   const auto get_E = [](const auto& component) { return component.GetForegroundModE() - component.GetBackgroundModE(); };
   const auto& section = *properties.Section;
   const Float64 centroid = -properties.YtopGirder;
   const auto line = CreateLevelLine(Y);
   const auto side = Y < centroid ? Side::Left : Side::Right; // the part on this side is clipped away
   Float64 Q = 0.0;
   for (IndexType i = 0; i < section.GetComponentCount(); i++)
   {
      const auto& component = section.GetComponent(i);
      if (component.GetComponentType() != WBFL::Geometry::SectionComponent::ComponentType::Structural) continue;
      const auto shape = component.GetShape().CreateClippedShape(line, side);
      if (!shape) continue;
      const auto part = shape->GetProperties();
      if (!IsZero(part.GetArea())) Q += get_E(component) * part.GetArea() * fabs(centroid - part.GetCentroid().Y());
   }
   return Q / get_E(section.GetComponent(0));
}
