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
#include "StrandPoiOrder.h"

bool AreStrandPointsOfInterestLast(pgsTypes::StrandDefinitionType strandDefinition, pgsTypes::AdjustableStrandType strandType, const AdjustableStrandOffsets& adjustable)
{
   // offsets are not used if the strands are entered by row or one by one
   if (!IsGridBasedStrandModel(strandDefinition)) return false;
   return strandType == pgsTypes::asHarped ? adjustable.End || adjustable.HarpingPoint : adjustable.Straight;
}
