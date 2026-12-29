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

#pragma once

#include <GenericBridgeModel/SectionCutTool.h>
#include <IFace/Bridge.h>

/// @brief Cuts the girders of the bridge model and calculates the properties of the sections
///
/// It doesn't know about points of interest and doesn't remember results. That is the job of its client.
class CGirderSectionCalculator
{
public:
   using Cut = WBFL::GenericBridgeTools::GirderSectionModel::Cut;
   using DeckOptions = WBFL::GenericBridgeTools::GirderSectionModel::DeckOptions;

   /// @param bridge the bridge. It must exist as long as this object.
   /// @param rule for the width of the deck that works together with a girder
   CGirderSectionCalculator(const WBFL::GenericBridge::Bridge& bridge, std::shared_ptr<const WBFL::GenericBridgeTools::FlangeWidthRule> rule);

   const WBFL::GenericBridgeTools::SectionCutTool& GetCutTool() const;

   /// @brief The origin of girder section coordinates. It is above the work point of a girder with a sloped top flange.
   static WBFL::Geometry::Point2d GetTopCenter(const WBFL::GenericBridge::GirderSection& girder);

   /// @brief What the properties of a girder section depend on
   struct GirderInput
   {
      StageIndexType Stage;
      pgsTypes::SectionPropertyType Type; ///< all but sptNetDeck
      DeckOptions Deck;
      Float64 E; ///< the section is transformed to a material with this modulus of elasticity
      Float64 DeckDepth; ///< the half depth of the section is for this depth of the deck
      bool TopHalfIsGirderOnly; ///< the area of the top half doesn't have the deck
   };

   /// @brief Properties of a girder with or without the deck. The section is in girder section coordinates.
   /// @param cut where to cut. The coordinates must be those of the bridge.
   SectProp CreateGirderProperties(const Cut& cut, const GirderInput& input) const;

   /// @brief Net properties of the deck alone, transformed to a material with modulus of elasticity E
   SectProp CreateDeckProperties(const Cut& cut, StageIndexType stageIdx, const DeckOptions& options, Float64 E) const;

   /// @brief The properties of a section if the girder had another modulus of elasticity. They are transformed to this modulus.
   static WBFL::Geometry::ShapeProperties CalculateProperties(const SectProp& properties, Float64 Egirder);

   /// @brief Creates the shape of a section, in girder section coordinates. Everything but the girder and the slab is cut out of it.
   /// @return the shape. nullptr if there isn't a section.
   static std::unique_ptr<WBFL::Geometry::Shape> CreateShape(const SectProp& properties);

   /// @brief First moment of area of the part below an elevation about the centroid, transformed to the material of the girder
   /// @param Y elevation in girder section coordinates. If it is above the centroid the part above it is used.
   static Float64 CalculateFirstMoment(const SectProp& properties, Float64 Y);

private:
   WBFL::GenericBridgeTools::SectionCutTool m_CutTool;
};
