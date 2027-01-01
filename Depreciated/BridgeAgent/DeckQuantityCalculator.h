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

#include <GenericBridgeModel/DeckShapeModel.h>

/// @brief Volume and surface area of the deck with its haunches, from cuts normal to the alignment
///
/// The last part of every span is left out, so both quantities are about 1/nSectionsPerSpan low. PGSuper has always calculated them this way, and
/// mainly uses their ratio. WBFL::GenericBridgeTools::DeckShapeModel::GetQuantities has the whole deck. Changing to it changes results.
class CDeckQuantityCalculator
{
public:
   using Quantities = WBFL::GenericBridgeTools::DeckShapeModel::Quantities;

   /// @param bridge the bridge. It must exist as long as this object.
   explicit CDeckQuantityCalculator(const WBFL::GenericBridge::Bridge& bridge);

   /// @return zero if the bridge doesn't have a deck
   Quantities GetQuantities(IndexType nSectionsPerSpan) const;

private:
   const WBFL::GenericBridge::Bridge& m_Bridge;
};
