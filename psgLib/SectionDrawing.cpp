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
#include <PsgLib/PsgLib.h>
#include <PsgLib/SectionDrawing.h>
#include <GeomModel/CompositeShape.h>
#include <Graphing/PointMapper.h>

void DrawSection(CDC* pDC, const WBFL::Graphing::PointMapper& mapper, const WBFL::Geometry::Shape& shape, const SectionDrawingTools& tools)
{
   if (const auto* composite = dynamic_cast<const WBFL::Geometry::CompositeShape*>(&shape))
   {
      for (IndexType i = 0; i < composite->GetShapeCount(); i++)
      {
         auto part = tools;
         if (composite->IsVoid(i))
         {
            part.SolidPen = tools.VoidPen;
            part.SolidBrush = tools.VoidBrush;
         }
         DrawSection(pDC, mapper, *composite->GetShape(i), part);
      }
      return;
   }

   std::vector<CPoint> points;
   for (const auto& point : shape.GetPolyPoints())
   {
      CPoint p;
      mapper.WPtoDP(point.X(), point.Y(), &p.x, &p.y);
      points.push_back(p);
   }
   if (points.empty()) return;

   CPen* pOldPen = tools.SolidPen ? pDC->SelectObject(tools.SolidPen) : nullptr;
   CBrush* pOldBrush = tools.SolidBrush ? pDC->SelectObject(tools.SolidBrush) : nullptr;
   pDC->Polygon(points.data(), (int)points.size());
   if (pOldBrush) pDC->SelectObject(pOldBrush);
   if (pOldPen) pDC->SelectObject(pOldPen);
}
