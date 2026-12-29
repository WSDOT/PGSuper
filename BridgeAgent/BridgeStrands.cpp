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
#include "BridgeStrands.h"
#include <System/Checks.h>
#include <algorithm>

namespace
{
   // PRESTRESSCONFIG::operator== has tolerances. These must be exactly the same, or the results would depend on what was asked before.
   bool HasSameStrands(const PRESTRESSCONFIG& a, const PRESTRESSCONFIG& b)
   {
      for (const auto type : { pgsTypes::Straight, pgsTypes::Harped, pgsTypes::Temporary })
      {
         if (a.GetStrandFill(type) != b.GetStrandFill(type)) return false;
      }
      const auto& debondA = a.Debond[pgsTypes::Straight];
      const auto& debondB = b.Debond[pgsTypes::Straight];
      return a.EndOffset == b.EndOffset && a.HpOffset == b.HpOffset &&
         std::equal(debondA.begin(), debondA.end(), debondB.begin(), debondB.end(), [](const auto& i, const auto& j) { return i.strandIdx == j.strandIdx && i.DebondLength == j.DebondLength; });
   }
}

void CBridgeStrands::Clear()
{
   m_Strands.clear();
}

void CBridgeStrands::Set(const CSegmentKey& segmentKey, StrandsPtr strands)
{
   PRECONDITION_NOT_NULL(strands);
   m_Strands[segmentKey] = { std::move(strands), std::nullopt, nullptr };
}

CBridgeStrands::StrandsPtr CBridgeStrands::Get(const CSegmentKey& segmentKey, const PRESTRESSCONFIG* pConfig) const
{
   const auto found = m_Strands.find(segmentKey);
   PRECONDITIONX(found != m_Strands.end(), _T("the strands of the segment aren't modeled"));
   auto& strands = found->second;
   if (!pConfig || !strands.Input->HasGrids()) return strands.Input;

   if (!strands.Config || !HasSameStrands(*strands.Config, *pConfig))
   {
      strands.Trial = std::make_shared<CSegmentStrands>(strands.Input->CreateTrial(*pConfig));
      strands.Config = *pConfig;
   }
   return strands.Trial;
}
