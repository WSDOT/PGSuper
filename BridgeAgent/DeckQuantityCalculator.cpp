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
#include "DeckQuantityCalculator.h"
#include <GeomModel/ShapeProperties.h>
#include <System/Checks.h>

CDeckQuantityCalculator::CDeckQuantityCalculator(const WBFL::GenericBridge::Bridge& bridge) : m_Bridge(bridge)
{
}

CDeckQuantityCalculator::Quantities CDeckQuantityCalculator::GetQuantities(IndexType nSectionsPerSpan) const
{
   PRECONDITION(0 < nSectionsPerSpan);

   Quantities total;
   if (m_Bridge.GetDeck() == nullptr) return total;

   using WBFL::GenericBridgeTools::DeckShapeModel;
   const DeckShapeModel shapes(m_Bridge);
   const auto alignment = m_Bridge.GetGeometry().GetBridgeAlignment();
   const auto first = m_Bridge.GetGeometry().GetPierLine(0)->GetStation();
   const auto measure = [&](Float64 Xb)
   {
      const auto slab = shapes.CreateSlabShape(alignment->IncrementStationBy(first, Xb), std::nullopt, DeckShapeModel::Bottom::Haunches);
      return Quantities{ slab->GetProperties().GetArea(), slab->GetPerimeter() };
   };

   // The cuts of a span follow those of the span before it, without its last part
   Float64 Xb = 0.0;
   auto previous = measure(Xb);
   for (SpanIndexType spanIdx = 0; spanIdx < m_Bridge.GetPierCount() - 1; spanIdx++)
   {
      const Float64 length = m_Bridge.GetSpanLength(spanIdx) / nSectionsPerSpan;
      for (IndexType i = 1; i < nSectionsPerSpan; i++)
      {
         Xb += length;
         const auto next = measure(Xb);
         total.Volume += length * (previous.Volume + next.Volume) / 2;
         total.SurfaceArea += length * (previous.SurfaceArea + next.SurfaceArea) / 2;
         previous = next;
      }
   }
   return total;
}
