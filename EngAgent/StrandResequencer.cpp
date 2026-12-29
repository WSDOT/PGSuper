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

#include "StdAfx.h"
#include "StrandResequencer.h"

pgsStrandResequencer::pgsStrandResequencer(const GirderLibraryEntry* pGdrEntry)
{
   ATLASSERT(pGdrEntry);
   m_pGdrEntry = pGdrEntry;

   ResetToLibraryDefault();
}

void pgsStrandResequencer::ResetToLibraryDefault()
{
   // Fill empty list in library order
   m_FillItemList.clear();

   GridIndexType numStrands = m_pGdrEntry->GetPermanentStrandGridSize();
   m_FillItemList.reserve(numStrands);

   m_MaxPermStrands = 0;
   for (GridIndexType is=0; is<numStrands; is++)
   {
      GirderLibraryEntry::psStrandType type;
      GridIndexType locGridIdx;
      m_pGdrEntry->GetGridPositionFromPermStrandGrid(is, &type, &locGridIdx);
      GridIndexType avslots;
      if(GirderLibraryEntry::stAdjustable == type)
      {
         Float64 xs, xe, xh, ys, ye, yh;
         m_pGdrEntry->GetHarpedStrandCoordinates(locGridIdx, &xs, &ys, &xh, &yh, &xe, &ye);

         avslots = ( IsZero(xs) && IsZero(xh) && IsZero(xe) ) ? 1 : 2;
      }
      else
      {
         Float64 xs, ys, xe, ye;
         bool bIsDebondable;
         m_pGdrEntry->GetStraightStrandCoordinates(locGridIdx,  &xs, &ys, &xe, &ye, &bIsDebondable);

         avslots = ( IsZero(xs) && IsZero(xe) ) ? 1 : 2;
      }

      m_MaxPermStrands += avslots;

      fillItem item(is, type, locGridIdx, avslots);
      m_FillItemList.push_back(item);
   }
}

void pgsStrandResequencer::MovePermLibraryIndexToNewLocation(GridIndexType libraryGridIdx, GridIndexType newGridIdx)
{
   // Not super efficient. Fortunately this shouldn't be called often
   fillItem shill(libraryGridIdx, GirderLibraryEntry::stStraight, 0, 0); // only first index matters, others are bogus
   FillItemListIterator iter = std::find(m_FillItemList.begin(), m_FillItemList.end(), shill);
   if (iter != m_FillItemList.end())
   {
      // Erase item from vector
      fillItem copy = *iter;
      m_FillItemList.erase(iter);

      // and insert copy where it goes
      FillItemListIterator insiter = m_FillItemList.begin();
      insiter += newGridIdx;

      if (insiter != m_FillItemList.end())
      {
         m_FillItemList.insert(insiter, copy);
      }
      else
      {
         m_FillItemList.push_back(copy);
      }
   }
   else
   {
      ATLASSERT(0); // should always be able to find a library value
   }
}

GridIndexType pgsStrandResequencer::GetPermanentStrandGridSize() const
{
   return m_FillItemList.size();
}

void pgsStrandResequencer::GetGridPositionFromPermStrandGrid(GridIndexType gridIdx, GridIndexType* permStrandGridIdx, GirderLibraryEntry::psStrandType* type, GridIndexType* libraryTypeGridIdx) const
{
   ATLASSERT(gridIdx<GetPermanentStrandGridSize());

   const fillItem ritem = m_FillItemList.at(gridIdx);

   *permStrandGridIdx  = ritem.m_LibraryFillIdx;
   *type               = ritem.m_strandType;
   *libraryTypeGridIdx = ritem.m_LocalLibFillIdx;
}

   // Return basic querying about strand ordering
StrandIndexType pgsStrandResequencer::GetNextNumPermanentStrands(StrandIndexType currNum) const
{
   StrandIndexType running_cnt=0;
   FillItemListConstIterator iter(m_FillItemList.begin());
   FillItemListConstIterator enditer(m_FillItemList.end());
   while (iter!=enditer)
   {
      StrandIndexType nslots = iter->m_AvailableSlots;

      running_cnt += nslots;
     
      if (currNum < running_cnt)
      {
         return running_cnt;
      }

      iter++;
   }

   return INVALID_INDEX; // not found
}

StrandIndexType pgsStrandResequencer::GetPreviousNumPermanentStrands(StrandIndexType currNum) const
{
   if (currNum<=0)
   {
      return INVALID_INDEX;
   }
   else
   {
      StrandIndexType prev_cnt=0;
      StrandIndexType running_cnt=0;

      FillItemListConstIterator iter(m_FillItemList.begin());
      FillItemListConstIterator enditer(m_FillItemList.end());
      while (iter!=enditer)
      {
         StrandIndexType nslots = iter->m_AvailableSlots;

         running_cnt += nslots;
        
         if (running_cnt >= currNum )
         {
            return prev_cnt;
         }

         iter++;
         prev_cnt = running_cnt;
      }

      // Tough call here - could return error. but just return highest possible count
      return running_cnt; 
   }
}

bool pgsStrandResequencer::IsValidNumPermanentStrands(StrandIndexType num) const
{
   if (num==0)
   {
      return true;
   }
   else if (num==INVALID_INDEX)
   {
      return false;
   }
   else
   {
      return GetNextNumPermanentStrands(num-1) != INVALID_INDEX;
   }
}

StrandIndexType pgsStrandResequencer::GetMaxPermanentStrands() const
{
   return m_MaxPermStrands;
}

void pgsStrandResequencer::ComputeNumStrands(StrandIndexType numPermStrands, StrandIndexType* pNStraightStrands, StrandIndexType* pNHarpedStrands) const
{
   if (numPermStrands==0)
   {
      *pNStraightStrands = 0;
      *pNHarpedStrands = 0;
   }
   else if ( !IsValidNumPermanentStrands(numPermStrands) )
   {
      *pNStraightStrands = INVALID_INDEX;
      *pNHarpedStrands   = INVALID_INDEX;
   }
   else
   {
      StrandIndexType ns(0), nh(0);
      StrandIndexType cnt(0);
      FillItemListConstIterator iter(m_FillItemList.begin());
      FillItemListConstIterator enditer(m_FillItemList.end());
      while (iter!=enditer)
      {
         const fillItem& rFill = *iter;
         StrandIndexType nslots = iter->m_AvailableSlots;

         if (GirderLibraryEntry::stStraight == rFill.m_strandType)
         {
            ns += nslots;
         }
         else
         {
            nh += nslots;
         }

         cnt += nslots;
         if (numPermStrands <= cnt)
         {
            ATLASSERT(numPermStrands == cnt); // should always be dead on from IsValidNumPermanentStrands
            break;
         }

         iter++;
      }

      ATLASSERT(ns + nh == numPermStrands);

      *pNStraightStrands = ns;
      *pNHarpedStrands   = nh;
   }
}

// return a config fill vector for given strand type
ConfigStrandFillVector pgsStrandResequencer::CreateStrandFill(GirderLibraryEntry::psStrandType stype, StrandIndexType numStrands) const
{
   ConfigStrandFillVector fillvec;
   if (GirderLibraryEntry::stStraight == stype)
   {
      // straight strands
      fillvec.assign(m_pGdrEntry->GetNumStraightStrandCoordinates(), 0); // one item for every grid point, which can have two strands

      if (0 < numStrands)
      {
         StrandIndexType cnt=0;
         FillItemListConstIterator iter(m_FillItemList.begin());
         FillItemListConstIterator enditer(m_FillItemList.end());
         bool found=false;
         while (iter!=enditer)
         {
            const fillItem& rFill = *iter;

            if (GirderLibraryEntry::stStraight == rFill.m_strandType)
            {
               StrandIndexType nslots = rFill.m_AvailableSlots;

               fillvec.at(rFill.m_LocalLibFillIdx) = nslots;
               cnt += nslots;

               if (numStrands <= cnt)
               {
                  ATLASSERT(cnt==numStrands); // clients should be smart enough to get right number of strands
                  found = true;
                  break;
               }
            }

            iter++;
         }

         ATLASSERT(found);
      }
   }
   else
   {
      // harped (adjustable) strands
      fillvec.assign(m_pGdrEntry->GetNumHarpedStrandCoordinates(), 0); // one item for every grid point, which can have two strands

      if (0 < numStrands)
      {
         StrandIndexType cnt=0;
         FillItemListConstIterator iter(m_FillItemList.begin());
         FillItemListConstIterator enditer(m_FillItemList.end());
         bool found=false;
         while (iter!=enditer)
         {
            const fillItem& rFill = *iter;

            if (GirderLibraryEntry::stAdjustable == rFill.m_strandType)
            {
               StrandIndexType nslots = rFill.m_AvailableSlots;

               fillvec.at(rFill.m_LocalLibFillIdx) = nslots;
               cnt += nslots;

               if (numStrands <= cnt)
               {
                  ATLASSERT(cnt==numStrands); // clients should be smart enough to get right number of strands
                  found = true;
                  break;
               }
            }

            iter++;
         }

         ATLASSERT(found);
      }
   }

   return fillvec;
}

StrandIndexType pgsStrandResequencer::GetPermanentStrandCountFromPermGridIndex(GridIndexType gridIndex) const
{
   if (m_FillItemList.size() <= gridIndex)
   {
      ATLASSERT(0);
      return INVALID_INDEX;
   }

   StrandIndexType num=0;
   for (GridIndexType ig=0; ig<=gridIndex; ig++)
   {
      num += m_FillItemList[ig].m_AvailableSlots;
   }

   return num;
}
