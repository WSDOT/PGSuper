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


#include "PsgLibLib.h"
#include <System\IStructuredLoad.h>
#include <System\IStructuredSave.h>

namespace WBFL::Reporter { class Chapter; }
class IEAFDisplayUnits;
class SpecLibraryEntryImpl;
namespace PGS {namespace Library{class DifferenceItem;};};

struct PSGLIBCLASS DuctSizeCriteria
{
   // see LRFD 5.4.6.2
   // Installation method not a parameter in determining factor starting with LRFD 10th Edition.
   // For LRFD 10th Edition and later, the DuctAreaRatio us stored in DuctAreaPullRatio variable
   Float64 DuctAreaPushRatio = 2.0; 
   Float64 DuctAreaPullRatio = 2.5; // This value is used for DuctAreaRatio for LRFD 10th Edition or later

   Float64 DuctDiameterRatio = 0.4;

   bool operator==(const DuctSizeCriteria& other) const;
   bool operator!=(const DuctSizeCriteria& other) const;
   bool Compare(const DuctSizeCriteria& other, const SpecLibraryEntryImpl& impl, std::vector<std::unique_ptr<PGS::Library::DifferenceItem>>& vDifferences,bool bReturnOnFirstDifference) const;

   void Report(WBFL::Reporter::Chapter* pChapter, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;

   void Save(WBFL::System::IStructuredSave* pSave) const;
   void Load(WBFL::System::IStructuredLoad* pLoad);
};

