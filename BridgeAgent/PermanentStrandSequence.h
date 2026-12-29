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

#include <PsgLib/GirderLibraryEntry.h>

/// @brief The numbers of permanent strands (straight and harped together) that a girder can have, in the order that they are filled
class CPermanentStrandSequence
{
public:
   explicit CPermanentStrandSequence(const GirderLibraryEntry& girderEntry);

   StrandIndexType GetMaxStrandCount() const;

   /// @brief The next larger number of strands, or INVALID_INDEX if there are none
   /// @param nStrands the number of strands. INVALID_INDEX is before the first one.
   StrandIndexType GetNext(StrandIndexType nStrands) const;

   /// @brief The next smaller number of strands, or INVALID_INDEX if there are none. The largest number for more strands than that.
   StrandIndexType GetPrevious(StrandIndexType nStrands) const;

private:
   std::vector<GirderLibraryEntry::StrandDefinitionType> m_Strands; // the index is the number of strands. ptNone if it isn't possible.

   bool IsValid(StrandIndexType nStrands) const;
};
