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

#include <GenericBridgeModel/Pier.h>
#include <PGSuperTypes.h>

class CPierData2;

/// @brief Creates the pier of the bridge model from the bridge description
class CPierBuilder
{
public:
   /// @brief What the bridge above the pier decides about it
   struct Superstructure
   {
      pgsTypes::PierType Connection;
      Float64 SkewAngle;
      WBFL::GenericBridge::LeftRight CurbLineOffset; ///< normal to the alignment
      std::vector<WBFL::Geometry::Point2d> DeckProfile; ///< from the alignment in the plane of the pier, with elevations
      Float64 DeckThickness;
      Float64 UpperCrossBeamHeight;
      Float64 UpperCrossBeamWidth;
      Float64 AlignmentOffset; ///< from the alignment to the bridge line
   };

   /// @param pier the input. It must exist as long as this object.
   CPierBuilder(const CPierData2& pier, const Superstructure& superstructure);

   std::shared_ptr<const WBFL::GenericBridge::Pier> CreatePier() const;

private:
   const CPierData2& m_Pier;
   const Superstructure& m_Superstructure;

   std::shared_ptr<const WBFL::GenericBridge::CrossBeam> CreateCrossBeam() const;
   WBFL::GenericBridge::ColumnLayout CreateColumnLayout() const;
   WBFL::GenericBridge::LeftRight GetOverhang() const;
};
