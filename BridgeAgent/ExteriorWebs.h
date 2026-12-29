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
#include <GenericBridgeModel/GirderSection.h>

/// @brief The index of the exterior web on a side of a girder
///
/// Slabs report that they don't have webs, because they don't have webs like an I-beam or a U-beam does. They still answer questions about the
/// concrete outside of and between their voids. The last web can't be found from the number of webs then, but slabs are symmetric, so the
/// first web stands for both sides.
WebIndexType GetExteriorWebIndex(const WBFL::GenericBridge::GirderSection& section, pgsTypes::SideType side);

/// @brief The distance from the centerline of a girder to the outside face of its exterior web. For slabs, this is the side of the slab.
/// Diaphragms between girders end here.
Float64 GetExteriorWebFaceDistance(const WBFL::GenericBridge::GirderSection& section, pgsTypes::SideType side);
