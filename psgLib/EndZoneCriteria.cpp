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
#include "StdAfx.h"
#include <PsgLib\EndZoneCriteria.h>
#include <EAF/EAFDisplayUnits.h>
#include <PsgLib/DifferenceItem.h>

using namespace WBFL::Reporter;

bool EndZoneCriteria::operator==(const EndZoneCriteria& other) const
{
   return !operator!=(other);
}

bool EndZoneCriteria::operator!=(const EndZoneCriteria& other) const
{
   return bCheckConfinement != other.bCheckConfinement or
      bDesignConfinement != other.bDesignConfinement or
      bCheckSplitting != other.bCheckSplitting or
      bDesignSplitting != other.bDesignSplitting or 
      bCheckHorizTensionTie != other.bCheckHorizTensionTie or
      !::IsEqual(SplittingZoneLengthFactor, other.SplittingZoneLengthFactor) or
      !::IsEqual(HorizTensionTieZoneLengthFactor, other.HorizTensionTieZoneLengthFactor);
}

bool EndZoneCriteria::Compare(const EndZoneCriteria& other, const SpecLibraryEntryImpl& impl, std::vector<std::unique_ptr<PGS::Library::DifferenceItem>>& vDifferences, bool bReturnOnFirstDifference) const
{
   bool bSame = true;
   if (operator!=(other))
   {
      bSame = false;
      vDifferences.emplace_back(std::make_unique<PGS::Library::DifferenceStringItem>(_T("Splitting and Confinement requirements are different"), _T(""), _T("")));
      if (bReturnOnFirstDifference) return false;
   }

   return bSame;
}

void EndZoneCriteria::Report(Chapter* pChapter, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   INIT_UV_PROTOTYPE(ForceUnitValue, force, pDisplayUnits->GetGeneralForceUnit(), true);

   Paragraph* pPara = new Paragraph(StyleManager::GetHeadingStyle());
   *pChapter << pPara;
   *pPara << _T("End Zone (Splitting and Confinement) Criteria") << rptNewLine;

   pPara = new Paragraph;
   *pChapter << pPara;

   if (bCheckSplitting)
   {
      if (WBFL::LRFD::BDSManager::Edition::FourthEditionWith2008Interims <= WBFL::LRFD::BDSManager::GetEdition())
      {
         *pPara << _T("Splitting zone length: h/") << SplittingZoneLengthFactor << _T(" (LRFD ") << WBFL::LRFD::LrfdCw8th(_T("5.10.10.1"), _T("5.9.4.4.1")) << _T(")") << rptNewLine;
      }
      else
      {
         *pPara << _T("Bursting zone length: h/") << SplittingZoneLengthFactor << _T(" (LRFD ") << WBFL::LRFD::LrfdCw8th(_T("5.10.10.1"), _T("5.9.4.4.1")) << _T(")") << rptNewLine;
      }
   }
   else
   {
      if (WBFL::LRFD::BDSManager::Edition::FourthEditionWith2008Interims <= WBFL::LRFD::BDSManager::GetEdition())
      {
         *pPara << _T("Splitting checks (LRFD ") << WBFL::LRFD::LrfdCw8th(_T("5.10.10.1"), _T("5.9.4.4.1")) << _T(") are disabled.") << rptNewLine;
      }
      else
      {
         *pPara << _T("Bursting checks (LRFD ") << WBFL::LRFD::LrfdCw8th(_T("5.10.10.1"), _T("5.9.4.4.1")) << _T(") are disabled.") << rptNewLine;
      }
   }

   if (bCheckConfinement)
   {
      *pPara << _T("Confinement checks (LRFD ") << WBFL::LRFD::LrfdCw8th(_T("5.10.10.2"), _T("5.9.4.4.2")) << _T(") are enabled.") << rptNewLine;
   }
   else
   {
      *pPara << _T("Confinement checks (LRFD ") << WBFL::LRFD::LrfdCw8th(_T("5.10.10.2"), _T("5.9.4.4.2")) << _T(") are disabled.") << rptNewLine;
   }

   if (WBFL::LRFD::BDSManager::Edition::TenthEdition2024 <= WBFL::LRFD::BDSManager::GetEdition())
   {
      if (bCheckHorizTensionTie)
         *pPara << _T("Horizontal Transverse Tension Tie Reinforcement checks (LRFD 5.9.4.4.3) are enabled.") << rptNewLine;
      else
         *pPara << _T("Horizontal Transverse Tension Tie Reinforcement checks (LRFD 5.9.4.4.3) are disabled.") << rptNewLine;

      *pPara << _T("Horizontal tension tie zone length: h/") << HorizTensionTieZoneLengthFactor << rptNewLine;
   }
}

void EndZoneCriteria::Save(WBFL::System::IStructuredSave* pSave) const
{
   pSave->BeginUnit(_T("EndZoneCriteria"), 3.0);
   pSave->Property(_T("CheckSplitting"), bCheckSplitting);
   pSave->Property(_T("DesignSplitting"), bDesignSplitting);
   pSave->Property(_T("SplittingZoneLengthFactor"), SplittingZoneLengthFactor);
   pSave->Property(_T("CheckConfinement"), bCheckConfinement);
   pSave->Property(_T("DesignConfinement"), bDesignConfinement);
   pSave->Property(_T("HorizontalTransverseTensionTie"), bCheckHorizTensionTie); // added in version 2
   pSave->Property(_T("HorizontalTransverseTensionTieZoneLengthFactor"), HorizTensionTieZoneLengthFactor); // added in version 3
   pSave->EndUnit();
}

void EndZoneCriteria::Load(WBFL::System::IStructuredLoad* pLoad)
{
   PRECONDITION(83 <= pLoad->GetVersion());

   if (!pLoad->BeginUnit(_T("EndZoneCriteria")))  THROW_LOAD(InvalidFileFormat, pLoad);

   auto version = pLoad->GetVersion();

   if (!pLoad->Property(_T("CheckSplitting"), &bCheckSplitting)) THROW_LOAD(InvalidFileFormat, pLoad);
   if (!pLoad->Property(_T("DesignSplitting"), &bDesignSplitting)) THROW_LOAD(InvalidFileFormat, pLoad);
   if (!pLoad->Property(_T("SplittingZoneLengthFactor"), &SplittingZoneLengthFactor)) THROW_LOAD(InvalidFileFormat, pLoad);
   if (!pLoad->Property(_T("CheckConfinement"), &bCheckConfinement)) THROW_LOAD(InvalidFileFormat, pLoad);
   if (!pLoad->Property(_T("DesignConfinement"), &bDesignConfinement)) THROW_LOAD(InvalidFileFormat, pLoad);

   if (1.0 < version)
   {
      // added in version 2
      if (!pLoad->Property(_T("HorizontalTransverseTensionTie"), &bCheckHorizTensionTie)) THROW_LOAD(InvalidFileFormat, pLoad);
   }

   if (2.0 < version)
   {
      // added in version 3
      if (!pLoad->Property(_T("HorizontalTransverseTensionTieZoneLengthFactor"), &HorizTensionTieZoneLengthFactor)) THROW_LOAD(InvalidFileFormat, pLoad);
   }

   if (!pLoad->EndUnit()) THROW_LOAD(InvalidFileFormat, pLoad);
}
