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
#include "ExteriorWebs.h"

WebIndexType GetExteriorWebIndex(const WBFL::GenericBridge::GirderSection& section, pgsTypes::SideType side)
{
   const auto nWebs = section.GetWebCount();
   return side == pgsTypes::stLeft || nWebs == 0 ? 0 : nWebs - 1;
}

Float64 GetExteriorWebFaceDistance(const WBFL::GenericBridge::GirderSection& section, pgsTypes::SideType side)
{
   const auto webIdx = GetExteriorWebIndex(section, side);
   return fabs(section.GetWebLocation(webIdx)) + section.GetWebThickness(webIdx) / 2;
}
