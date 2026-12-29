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
#include <optional>

class CTimelineManager;

/// @brief The deck casting region that the diaphragm at a pier between two girder groups is cast with
/// @param pierIdx the pier
/// @param spanIdx the span with the girder that ends at the diaphragm
/// @return nothing if the bridge doesn't have a deck. Its timeline doesn't have an event to cast one.
std::optional<IndexType> FindDiaphragmCastingRegion(const CTimelineManager& timeline, PierIndexType pierIdx, SpanIndexType spanIdx);
