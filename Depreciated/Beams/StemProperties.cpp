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

// MultiWebDistFactorEngineer.cpp : Implementation of MultiWebDistFactorEngineer
// Not built. From MultiWebDistFactorEngineer::GetGirderDF: replaces the properties of the girder with those of the stem, for deck bulb tees and
// multi-web tees without a structural deck. It uses GenericBridgeModel/GirderSection.h, GeomModel/Polygon.h, and GeomModel/ShapeProperties.h.

      if (m_BeamType == BeamType::DeckBulbTee || m_BeamType == BeamType::MultiWebTee)
      {
         // Ag and Ig is just the stem
         // Get the top flange shape and subtract it from the total girder shape to get the stem by itself
         const auto girder_section = pGirder->GetGirderSection(spPoi);
         if (const auto* flange_points = dynamic_cast<const WBFL::GenericBridge::FlangePoints*>(girder_section.get()))
         {
            const auto top_flange = flange_points->GetTopFlangePoints();

            WBFL::Geometry::Polygon flange_shape;
            flange_shape.AddPoint(top_flange.RightBottom);
            flange_shape.AddPoint(top_flange.RightTop);
            flange_shape.AddPoint(top_flange.Center);
            flange_shape.AddPoint(top_flange.LeftTop);
            flange_shape.AddPoint(top_flange.LeftBottom);

            const auto flange_properties = flange_shape.GetProperties();
            const Float64 Aflange = flange_properties.GetArea();
            const Float64 Iflange = flange_properties.GetIxx();
            const Float64 Ytflange = flange_properties.GetYtop();
            const Float64 Ybflange = flange_properties.GetYbottom();
            Float64 Hflange = Ytflange + Ybflange;

            // Stem = Girder - Flange
            Float64 Astem = plldf->Ag - Aflange;
            Float64 Ystem = (plldf->Ag*plldf->Yt - Aflange*Ytflange) / Astem; // Treat Aflange as a "hole"... hence the subtraction.... Ystem is measured from top of original section

            // Use parallel axis theorem to get Istem about stem CGx axis
            Float64 Istem = plldf->Ig + plldf->Ag*(plldf->Yt - Ystem)*(plldf->Yt - Ystem) - (Iflange + Aflange*(Ytflange - Ystem)*(Ytflange - Ystem));

            plldf->Ag = Astem;
            plldf->Ig = Istem;
            plldf->Yt = Ystem - Hflange; // measured from the top of the stem
            plldf->ts = (plldf->ts + Hflange) / 2; // average top flange thickness
            plldf->eg = plldf->Yt + plldf->ts / 2;
         }
      }
