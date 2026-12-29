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

#include <PGSuperTypes.h>
#include <PsgLib\GirderLibraryEntry.h>
#include <vector>

// The class below can be used to create a new strand sequence (fill order) that varies from the
// girder library sequence. The new sequence can then reference into the library entries straight and 
// harped strand grids, and be used to compute ConfigStrandFillVector's
class pgsStrandResequencer
{
public:
   pgsStrandResequencer() = delete;
   pgsStrandResequencer(const GirderLibraryEntry* pGdrEntry);

   // Functions for resequencing and computing library locations from new sequence
   ////////////////////////////////////////////////////////////////////////////////
   // Set fill back to library defaults
   void ResetToLibraryDefault();

   // Move a strand location using the original library index to a specific location in the 
   // reordered grid. This will remove the strand from its current location and insert it at the new
   void MovePermLibraryIndexToNewLocation(GridIndexType libraryGridIdx, GridIndexType newGridIdx);

   // Return reordered strand grid locations referenced to library permanent grid, and individual grids
   GridIndexType GetPermanentStrandGridSize() const;
   void GetGridPositionFromPermStrandGrid(GridIndexType gridIdx, GridIndexType* libraryPermStrandGridIdx, GirderLibraryEntry::psStrandType* type, GridIndexType* libraryTypeGridIdx) const;

   // Return basic querying about strand ordering
   // INVALID_INDEX is returned if can't find value
   StrandIndexType GetNextNumPermanentStrands(StrandIndexType prevNum) const;
   StrandIndexType GetPreviousNumPermanentStrands(StrandIndexType nextNum) const; 
   bool IsValidNumPermanentStrands(StrandIndexType num) const;
   StrandIndexType GetMaxPermanentStrands() const;

   // Compute the number of straight and harped strands based total permanent strands
   // Will return INVALID_INDEX for both if bad num perm
   void ComputeNumStrands(StrandIndexType numPermStrands, StrandIndexType* pNStraightStrands, StrandIndexType* pNHarpedStrands) const;

   // return a config fill vector for given strand type
   ConfigStrandFillVector CreateStrandFill(GirderLibraryEntry::psStrandType type, StrandIndexType numStrands) const; 

   StrandIndexType GetPermanentStrandCountFromPermGridIndex(GridIndexType gridIndex) const;

private:
   const GirderLibraryEntry* m_pGdrEntry;

   // Data structure to hold resequenced strand data
   struct fillItem
   {
      GridIndexType                    m_LibraryFillIdx;  // Permanent fill index in library
      GirderLibraryEntry::psStrandType m_strandType;
      GridIndexType                    m_LocalLibFillIdx; // Fill index in library for strand type
      StrandIndexType                  m_AvailableSlots;  // 1 or 2 depending on x location

      fillItem(GridIndexType libraryFillIdx, GirderLibraryEntry::psStrandType strandType, 
               GridIndexType localLibFillIdx, StrandIndexType availableSlots):
      m_LibraryFillIdx(libraryFillIdx),m_strandType(strandType), m_LocalLibFillIdx(localLibFillIdx),m_AvailableSlots(availableSlots)
      {
      }

      bool operator == (const fillItem& rOther) const
      {
         return m_LibraryFillIdx == rOther.m_LibraryFillIdx; // weak equals
      }

   private:
      fillItem();

   };

   typedef std::vector<fillItem> FillItemList;
   typedef FillItemList::iterator FillItemListIterator;
   typedef FillItemList::const_iterator FillItemListConstIterator;

   FillItemList m_FillItemList;
   StrandIndexType m_MaxPermStrands;
};
