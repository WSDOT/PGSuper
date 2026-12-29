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

#include "StrandModelBuilder.h"
#include <PGSuperTypes.h>
#include <optional>

class GirderLibraryEntry;

/// @brief Converts between the ways that the vertical adjustment of harped strands is measured, at one end or harping point of a girder
///
/// The absolute offset is how far the strands are moved up from the strand grid.
class CHarpedStrandOffsetCalculator
{
public:
   using Range = CStrandModelBuilder::Range;

   /// @param girderEntry the girder in the library. It must exist as long as this object.
   /// @param type how the adjustable strands are used
   /// @param grid the places for harped strands
   /// @param isEnd true for an end of the girder, false for a harping point
   /// @param Hg height of the girder there
   /// @param endFill the strands at the grid points at the ends of the girder
   CHarpedStrandOffsetCalculator(const GirderLibraryEntry& girderEntry, pgsTypes::AdjustableStrandType type, const WBFL::GenericBridge::StrandGrid& grid, bool isEnd, Float64 Hg, const WBFL::GenericBridge::StrandFill& endFill);

   /// @brief The lowest and the highest absolute offset. Both are 0 if there are no strands.
   Range GetRange() const;

   /// @brief The absolute offset for an offset that is measured in another way. 0 if there are no strands.
   Float64 GetAbsoluteOffset(HarpedStrandOffsetType measurementType, Float64 offset) const;

private:
   const GirderLibraryEntry& m_GirderEntry;
   Range m_Limits;
   bool m_IsEnd;
   Float64 m_Hg;
   WBFL::GenericBridge::FilledStrandGrid m_Strands; // not adjusted
};
