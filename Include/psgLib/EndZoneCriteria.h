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

/// @brief Create for girder end zones at prestress release.
/// This is the splitting and confinement criteria of LRFD 5.9.4 (pre2017: 5.10.10)
struct PSGLIBCLASS EndZoneCriteria
{
   bool bCheckSplitting = true;
   bool bCheckConfinement = true;
   bool bDesignSplitting = true;
   bool bDesignConfinement = true;
   bool bCheckHorizTensionTie = true; // new criteria for LRFD 10th Edition, 5.9.4.4.3

   Float64 SplittingZoneLengthFactor = 4.0; ///< Splitting zone length h/n (h/4 or h/5) per LRFD 5.9.4.4.1 (pre2017: 5.10.10.1)
   Float64 HorizTensionTieZoneLengthFactor = 4.0; ///< Horizontal tension tie zone length h/n (h/4) per LRFD 5.9.4.4.3

   bool operator==(const EndZoneCriteria& other) const;
   bool operator!=(const EndZoneCriteria& other) const;
   bool Compare(const EndZoneCriteria& other, const SpecLibraryEntryImpl& impl, std::vector<std::unique_ptr<PGS::Library::DifferenceItem>>& vDifferences, bool bReturnOnFirstDifference) const;

   void Report(WBFL::Reporter::Chapter* pChapter, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;

   void Save(WBFL::System::IStructuredSave* pSave) const;
   void Load(WBFL::System::IStructuredLoad* pLoad);
};

