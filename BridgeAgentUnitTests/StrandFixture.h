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

#include <SegmentStrands.h>

namespace BridgeAgentUnitTests
{
   // Two harped strands in a segment that is 50 long, with these elevations at the ends and at the harping points (20 and 30), from the top of the girder
   inline CSegmentStrands CreateHarpedStrands(const WBFL::GenericBridge::GirderSegment& segment, const std::array<Float64, 4>& Y)
   {
      using namespace WBFL::GenericBridge;
      using Model = CSegmentStrandModel;
      Model::Grids grids;
      grids.Straight.fill(StrandGrid({ { 0.5, 1.0 } }));
      grids.Temporary.fill(StrandGrid({ { 0.5, 1.0 } }));
      for (size_t i = 0; i < Y.size(); i++) grids.Harped[i] = StrandGrid({ { 0.1, Y[i] } });
      grids.HarpingPoints = { 0.0, 20.0, 30.0, 50.0 };
      auto model = std::make_shared<Model>(segment, grids);
      Model::Arrangement arrangement;
      arrangement.Fill = { StrandFill{ 0 }, StrandFill{ 0 }, StrandFill{ 0 } };
      arrangement.Fill[static_cast<size_t>(StrandType::Harped)] = { 2 };
      model->SetArrangement(arrangement);
      return CSegmentStrands(segment, model);
   }
}
