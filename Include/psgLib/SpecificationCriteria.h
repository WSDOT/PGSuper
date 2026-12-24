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
#include <Lrfd/BDSManager.h>


namespace WBFL::Reporter { class Chapter; }
class IEAFDisplayUnits;
class SpecLibraryEntryImpl;
namespace PGS {namespace Library{class DifferenceItem;};};


struct PSGLIBCLASS SpecificationCriteria
{
   bool bUseCurrentSpecification = true;
   WBFL::LRFD::BDSManager::Edition Edition = WBFL::LRFD::BDSManager::Edition::NinthEdition2020;
   WBFL::LRFD::BDSManager::Units Units = WBFL::LRFD::BDSManager::Units::US;
   std::_tstring Description;

   bool Compare(const SpecificationCriteria& other, const SpecLibraryEntryImpl& impl, std::vector<std::unique_ptr<PGS::Library::DifferenceItem>>& vDifferences,bool bReturnOnFirstDifference) const;

   void Report(WBFL::Reporter::Chapter* pChapter, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;

   void Save(WBFL::System::IStructuredSave* pSave) const;
   void Load(WBFL::System::IStructuredLoad* pLoad);



   /// @brief Returns the description string
   /// @param bApplySymbolSubstitution if true, replaces %BDS% in the description string with the name of the specification edition
   /// @return 
   std::_tstring GetDescription(bool bApplySymbolSubstitution = true) const;

   /// @brief Returns the specification edition
   WBFL::LRFD::BDSManager::Edition GetEdition() const;
};
