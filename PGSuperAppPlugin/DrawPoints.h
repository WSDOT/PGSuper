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

#include <GeomModel/Primitives.h>
#include <Graphing/PointMapper.h>

#include <vector>

// Functions that draw a sequence of points of the model in the window of a control
namespace PGS
{
   namespace Drawing
   {
      inline std::vector<CPoint> ToDevicePoints(const WBFL::Graphing::PointMapper& mapper, const std::vector<WBFL::Geometry::Point2d>& points)
      {
         std::vector<CPoint> devicePoints;
         devicePoints.reserve(points.size());
         for (const auto& point : points)
         {
            LONG dx, dy;
            mapper.WPtoDP(WBFL::Graphing::Point(point.X(), point.Y()), &dx, &dy);
            devicePoints.emplace_back(dx, dy);
         }
         return devicePoints;
      }

      /// Draws a closed polygon that is filled with the current brush. Nothing is drawn if there are no points.
      inline void DrawPolygon(CDC* pDC, const WBFL::Graphing::PointMapper& mapper, const std::vector<WBFL::Geometry::Point2d>& points)
      {
         const auto devicePoints = ToDevicePoints(mapper, points);
         if (!devicePoints.empty())
         {
            pDC->Polygon(devicePoints.data(), (int)devicePoints.size());
         }
      }

      /// Draws connected lines. Nothing is drawn if there are no points.
      inline void DrawPolyline(CDC* pDC, const WBFL::Graphing::PointMapper& mapper, const std::vector<WBFL::Geometry::Point2d>& points)
      {
         const auto devicePoints = ToDevicePoints(mapper, points);
         if (!devicePoints.empty())
         {
            pDC->Polyline(devicePoints.data(), (int)devicePoints.size());
         }
      }
   }
}
