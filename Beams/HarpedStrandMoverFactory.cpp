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
#include <Beams/HarpedStrandMoverFactory.h>
#include <GeomModel/Polygon.h>

using WBFL::GenericBridge::HarpedStrandMover;

namespace
{
   std::shared_ptr<const WBFL::Geometry::Shape> CreateShape(const std::vector<WBFL::Geometry::Point2d>& points)
   {
      auto polygon = std::make_shared<WBFL::Geometry::Polygon>();
      for (const auto& point : points) polygon->AddPoint(point);
      return polygon;
   }
}

void PGS::Beams::AddVerticalWeb(HarpedStrandMover& mover, Float64 X, Float64 width, Float64 height, Float64 top)
{
   const Float64 left = X - width / 2;
   const Float64 right = X + width / 2;
   const Float64 bottom = -top - height;
   mover.AddRegion(CreateShape({ { left, bottom }, { left, -top }, { right, -top }, { right, bottom } }));
}

std::shared_ptr<const HarpedStrandMover> PGS::Beams::CreateVerticalWebMover(const std::vector<Float64>& webs, Float64 width, Float64 height)
{
   auto mover = std::make_shared<HarpedStrandMover>();
   for (const Float64 X : webs) AddVerticalWeb(*mover, X, width, height);
   return mover;
}

std::shared_ptr<const HarpedStrandMover> PGS::Beams::CreateSlopedWebMover(Float64 bottomWidth, Float64 thickness, Float64 slope, Float64 height)
{
   const Float64 run = 1.0 / slope;
   const Float64 width = thickness * sqrt(slope * slope + 1) / slope; // of the web, measured level
   const Float64 bottom = bottomWidth / 2; // outside of the web
   const Float64 top = bottom + height * run;
   auto mover = std::make_shared<HarpedStrandMover>();
   for (const Float64 side : { -1.0, 1.0 })
   {
      mover->AddRegion(CreateShape({ { side * bottom, -height }, { side * top, 0.0 }, { side * (top - width), 0.0 }, { side * (bottom - width), -height } }), side * run);
   }
   return mover;
}
