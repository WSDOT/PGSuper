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

#include <Beams/BeamsExp.h>
#include <GenericBridgeModel/HarpedStrandMover.h>
#include <memory>
#include <vector>

/// @file
/// Helpers for beam types that create a HarpedStrandMover. The webs are in girder coordinates, with the origin at the top center of the girder.

namespace PGS
{
   namespace Beams
   {
      /// @brief Adds a vertical web
      /// @param X center of the web
      /// @param width width of the web
      /// @param height height of the web
      /// @param top distance from the top of the girder down to the top of the web
      BEAMSFUNC void AddVerticalWeb(WBFL::GenericBridge::HarpedStrandMover& mover, Float64 X, Float64 width, Float64 height, Float64 top = 0.0);

      /// @brief Creates the mover of a girder with vertical webs that have the same width
      /// @param webs center of each web
      BEAMSFUNC std::shared_ptr<const WBFL::GenericBridge::HarpedStrandMover> CreateVerticalWebMover(const std::vector<Float64>& webs, Float64 width, Float64 height);

      /// @brief Creates the mover of a U girder
      /// @param bottomWidth from the outside of one web to the outside of the other one at the bottom of the girder
      /// @param thickness of a web, normal to it
      /// @param slope of the webs, rise over run
      /// @param height of the girder
      BEAMSFUNC std::shared_ptr<const WBFL::GenericBridge::HarpedStrandMover> CreateSlopedWebMover(Float64 bottomWidth, Float64 thickness, Float64 slope, Float64 height);
   };
};
