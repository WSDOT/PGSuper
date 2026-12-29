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

#include <GenericBridgeModel/Bridge.h>
#include <Stability/StabilityProblem.h>
#include <memory>

/// @brief Gives the stability analysis of a segment the girder sections and the bars it needs for the higher tension stress limit
class CBondedReinforcementProvider : public WBFL::Stability::IAlternateTensStressDataProvider
{
public:
   /// @param bridge the bridge model
   /// @param girderID a girder of the bridge model
   /// @param segIdx the segment that is analyzed. Locations are measured from its start.
   CBondedReinforcementProvider(std::shared_ptr<const WBFL::GenericBridge::Bridge> bridge, GirderIDType girderID, SegmentIndexType segIdx);

   std::shared_ptr<const WBFL::Geometry::Shape> GetGirderShape(Float64 Xs) const override;
   WBFL::GenericBridge::RebarSection GetRebarSection(Float64 Xs) const override;

private:
   std::shared_ptr<const WBFL::GenericBridge::Bridge> m_Bridge;
   GirderIDType m_GirderID;
   SegmentIndexType m_SegmentIdx;
};
