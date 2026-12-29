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

#include <GenericBridgeModel/Material.h>
#include <functional>

/// @brief A material of the bridge model with properties that are calculated when they are needed
///
/// The age adjusted modulus depends on the volume and the surface area of the part, which are calculated with the bridge model.
/// It can't be calculated while the bridge model is built.
class CCalculatedMaterial : public WBFL::GenericBridge::Material
{
public:
   using Property = std::function<Float64(IntervalIndexType)>;

   CCalculatedMaterial(Property E, Property density) : m_E(std::move(E)), m_Density(std::move(density)) {}

   Float64 GetE(StageIndexType stageIdx) const override { return m_E(stageIdx); }
   Float64 GetDensity(StageIndexType stageIdx) const override { return m_Density(stageIdx); }

private:
   Property m_E;
   Property m_Density;
};
