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

#include <System/IStructuredLoad.h>
#include <System/IStructuredSave.h>
#include "PsgLibLib.h"
#include <System\ValidationReport.h>
#include <PsgLib\HaulTruckLibraryEntry.h>

/*****************************************************************************
CLASS 
   CHandlingData

   Utility class for lifting and transportation handling data.

DESCRIPTION
   Utility class for lifting and transportation handling data.

LOG
   rab : 05.27.208 : Created file
*****************************************************************************/

class PSGLIBCLASS CHandlingData
{
public:
   CHandlingData();
   CHandlingData(const CHandlingData& rOther) = default;
   ~CHandlingData() = default;

   CHandlingData& operator = (const CHandlingData& rOther) = default;
   bool operator==(const CHandlingData& rOther) const;
   bool operator!=(const CHandlingData& rOther) const;

   /// Adds the problems in this input to the report
   void Validate(WBFL::System::ValidationReport& report) const;

   void Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress);
   void Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress);

   Float64 LeftReleasePoint, RightReleasePoint; // dist from left/right end of segment to support point at release (-1==END, -2==BRG)
   Float64 LeftStoragePoint, RightStoragePoint; // distance from left/right end of segment to storage support point (-1==BRG)
   Float64 LeftLiftPoint, RightLiftPoint; // distance from left/right end of segment to lift point
   Float64 LeadingSupportPoint, TrailingSupportPoint;
   std::_tstring HaulTruckName;
   const HaulTruckLibraryEntry* pHaulTruckLibraryEntry;


#if defined _DEBUG
   void AssertValid();
#endif
};
