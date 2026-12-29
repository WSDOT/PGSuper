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
#include "DeckCastingRegions.h"

#include <PsgLib/CastDeckActivity.h>
#include <PsgLib/TimelineEvent.h>
#include <PsgLib/TimelineManager.h>
#include <System/Checks.h>
#include <algorithm>

std::optional<IndexType> FindDiaphragmCastingRegion(const CTimelineManager& timeline, PierIndexType pierIdx, SpanIndexType spanIdx)
{
   const auto eventIdx = timeline.GetCastDeckEventIndex();
   if (eventIdx == INVALID_INDEX) return std::nullopt;

   const auto& activity = timeline.GetEventByIndex(eventIdx)->GetCastDeckActivity();
   if (activity.GetCastingType() != CCastDeckActivity::Staged) return 0; // the entire deck is one region

   const auto& regions = activity.GetCastingRegions();
   const auto found = std::find_if(regions.begin(), regions.end(), [=](const auto& region)
   {
      return region.m_Index == (region.m_Type == CCastingRegion::Pier ? pierIdx : spanIdx);
   });
   PRECONDITION_FOUND(found != regions.end(), pierIdx);
   return found - regions.begin();
}
