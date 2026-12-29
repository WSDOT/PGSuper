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

#include "stdafx.h"
#include "PermanentStrandSequence.h"

CPermanentStrandSequence::CPermanentStrandSequence(const GirderLibraryEntry& girderEntry) :
   m_Strands(girderEntry.GetPermanentStrands())
{
}

StrandIndexType CPermanentStrandSequence::GetMaxStrandCount() const
{
   return m_Strands.size() - 1; // there is always an item for no strands
}

StrandIndexType CPermanentStrandSequence::GetNext(StrandIndexType nStrands) const
{
   if (nStrands == INVALID_INDEX) return 0;
   for (auto n = nStrands + 1; n <= GetMaxStrandCount(); n++)
   {
      if (IsValid(n)) return n;
   }
   return INVALID_INDEX;
}

StrandIndexType CPermanentStrandSequence::GetPrevious(StrandIndexType nStrands) const
{
   if (GetMaxStrandCount() < nStrands) return GetMaxStrandCount();
   for (auto n = nStrands; 0 < n; n--)
   {
      if (IsValid(n - 1)) return n - 1;
   }
   return INVALID_INDEX;
}

bool CPermanentStrandSequence::IsValid(StrandIndexType nStrands) const
{
   return m_Strands[nStrands] != GirderLibraryEntry::ptNone;
}
