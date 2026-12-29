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

#include "SegmentStrands.h"
#include <PsgLib/Keys.h>
#include <map>

/// @brief The prestressing strands of all segments of the bridge, and those of trial designs
class CBridgeStrands
{
public:
   using StrandsPtr = std::shared_ptr<const CSegmentStrands>;

   void Clear();

   /// @brief Sets the strands that are input for a segment
   void Set(const CSegmentKey& segmentKey, StrandsPtr strands);

   /// @brief The strands of a segment
   /// @param pConfig a trial design, or nullptr for the strands that are input. Strands that are input one by one don't have trial designs, so it isn't used for them.
   StrandsPtr Get(const CSegmentKey& segmentKey, const PRESTRESSCONFIG* pConfig = nullptr) const;

private:
   struct Strands
   {
      StrandsPtr Input;
      std::optional<PRESTRESSCONFIG> Config; // of the last trial design. Many questions are asked about each one.
      StrandsPtr Trial;
   };
   mutable std::map<CSegmentKey, Strands> m_Strands;
};
