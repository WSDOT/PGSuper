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

#include "SegmentStrandModel.h"
#include <PGSuperTypes.h>
#include <optional>
#include <vector>

class CDirectStrandFillCollection;
class GirderLibraryEntry;

/// @brief The order in which the grid points of a girder are filled when only the number of strands is given
class CStrandFillPattern
{
public:
   using StrandFill = WBFL::GenericBridge::StrandFill;

   /// @param maxFill the number of strands that fit at each grid point, in the order they are filled
   /// @param canHaveSingleStrand true if the first grid point can have one strand instead of two, for an odd number of harped strands
   explicit CStrandFillPattern(StrandFill maxFill, bool canHaveSingleStrand = false);

   /// @brief The pattern of a girder in the library
   /// @param type straight, harped or temporary
   static CStrandFillPattern Create(const GirderLibraryEntry& girderEntry, pgsTypes::StrandType type);

   /// @brief The pattern of the strand grids of a segment
   /// @param type straight, harped or temporary
   static CStrandFillPattern Create(const CSegmentStrandModel::Grids& grids, pgsTypes::StrandType type);

   const StrandFill& GetMaxFill() const;
   StrandIndexType GetMaxStrandCount() const;

   /// @brief The strands at each grid point. Empty if this number of strands doesn't fit exactly.
   std::optional<StrandFill> FindFill(StrandIndexType nStrands) const;

   /// @brief The strands at each grid point. If this number of strands doesn't fit exactly there is one more, and there are never more than fit.
   StrandFill CreateFill(StrandIndexType nStrands) const;

   /// @brief The strands at each grid point when the grid points are selected directly. There are never more strands than fit.
   StrandFill CreateFill(const CDirectStrandFillCollection& directFill) const;

   /// @brief The grid point of a strand when all grid points are full
   GridIndexType GetGridIndex(StrandIndexType strandIdx) const;

   /// @brief The strands at a grid point when all grid points are full. The second one is INVALID_INDEX if only one strand fits.
   std::pair<StrandIndexType, StrandIndexType> GetStrands(GridIndexType gridIdx) const;

   /// @brief The next larger number of strands that fits. INVALID_INDEX if there isn't one.
   StrandIndexType GetNext(StrandIndexType nStrands) const;

   /// @brief The next smaller number of strands that fits
   /// @param nStrands at least 1
   StrandIndexType GetPrevious(StrandIndexType nStrands) const;

private:
   StrandFill m_MaxFill;
   StrandIndexType m_MaxStrandCount;
   bool m_CanHaveAnyNumber;
};
