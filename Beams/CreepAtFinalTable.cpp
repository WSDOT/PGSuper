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

// CreepAtFinalTable.cpp : Implementation of CCreepAtFinalTable
#include "stdafx.h"
#include "Beams.h"
#include "CreepAtFinalTable.h"
#include <IFace\Bridge.h>
#include <IFace\Project.h>
#include <IFace\Intervals.h>
#include <IFace/PointOfInterest.h>

#include <PsgLib\SpecLibraryEntry.h>
#include <psgLib/SpecificationCriteria.h>
#include <PsgLib\GirderMaterial.h>


CCreepAtFinalTable::CCreepAtFinalTable(ColumnIndexType NumColumns, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) :
rptRcTable(NumColumns,0)
{
   DEFINE_UV_PROTOTYPE( spanloc,     pDisplayUnits->GetSpanLengthUnit(),      false );
   DEFINE_UV_PROTOTYPE( gdrloc,      pDisplayUnits->GetSpanLengthUnit(),      false );
   DEFINE_UV_PROTOTYPE( offset,      pDisplayUnits->GetSpanLengthUnit(),      false );
   DEFINE_UV_PROTOTYPE( mod_e,       pDisplayUnits->GetModEUnit(),            false );
   DEFINE_UV_PROTOTYPE( force,       pDisplayUnits->GetGeneralForceUnit(),    false );
   DEFINE_UV_PROTOTYPE( area,        pDisplayUnits->GetAreaUnit(),            false );
   DEFINE_UV_PROTOTYPE( mom_inertia, pDisplayUnits->GetMomentOfInertiaUnit(), false );
   DEFINE_UV_PROTOTYPE( ecc,         pDisplayUnits->GetComponentDimUnit(),    false );
   DEFINE_UV_PROTOTYPE( moment,      pDisplayUnits->GetMomentUnit(),          false );
   DEFINE_UV_PROTOTYPE( stress,      pDisplayUnits->GetStressUnit(),          false );
   DEFINE_UV_PROTOTYPE( time,        pDisplayUnits->GetWholeDaysUnit(),        false );

   scalar.SetFormat( WBFL::System::NumericFormatTool::Format::Automatic );
   scalar.SetWidth(7);
   scalar.SetPrecision(3);
}

CCreepAtFinalTable* CCreepAtFinalTable::PrepareTable(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
   GET_IFACE2(pBroker,ISegmentData,pSegmentData);
   const CStrandData* pStrands = pSegmentData->GetStrandData(segmentKey);

   GET_IFACE2(pBroker,ISpecification,pSpec);
   std::_tstring strSpecName = pSpec->GetSpecification();

   GET_IFACE2(pBroker,ILibrary,pLib);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry( strSpecName.c_str() );

   GET_IFACE2(pBroker,IStrandGeometry,pStrandGeom);
   StrandIndexType NtMax = pStrandGeom->GetMaxStrands(segmentKey,pgsTypes::Temporary);

   GET_IFACE2(pBroker,ISectionProperties,pSectProp);
   pgsTypes::SectionPropertyMode spMode = pSectProp->GetSectionPropertiesMode();

   GET_IFACE2(pBroker, IIntervals, pIntervals);
   IntervalIndexType releaseIntervalIdx = pIntervals->GetPrestressReleaseInterval(segmentKey);

   GET_IFACE2(pBroker, IGirder, pGirder);
   bool bIsPrismatic = pGirder->IsPrismatic(releaseIntervalIdx, segmentKey);

   GET_IFACE2(pBroker, IBridge, pBridge);
   bool bIsAsymmetric = pBridge->HasAsymmetricGirders() || pBridge->HasAsymmetricPrestressing() ? true : false;

   // Create and configure the table
   ColumnIndexType numColumns = 8; // Location, Kdf, fcgp, dfpSR, dfpCR, dfpR1, dfcd, dfpCD

   if ( 0 < NtMax )
   {
      if ( pStrands->GetTemporaryStrandUsage() == pgsTypes::ttsPretensioned )
      {
         numColumns++; // dfptr
      }
      else
      {
         numColumns+=2; // dfpp, dfptr
      }
   }

   if (bIsPrismatic)
   {
      if (bIsAsymmetric)
      {
         numColumns += 2; // epsx, epsy
      }
      else
      {
         numColumns++; // eps
      }
   }
   else
   {
      if (bIsAsymmetric)
      {
         numColumns += 6; // Ag, Ixx, Iyy, Ixy, epsx, epsy
      }
      else
      {
         numColumns += 3; // Ag, Ig, eps
      }
   }

   CCreepAtFinalTable* table = new CCreepAtFinalTable( numColumns, pDisplayUnits );
   rptStyleManager::ConfigureTable(table);

   
   table->m_pStrands = pStrands;
   table->m_NtMax = NtMax;
   table->m_bIsPrismatic = bIsPrismatic;
   table->m_bIsAsymmetric = bIsAsymmetric;

   std::_tstring strImagePath(rptStyleManager::GetImagePath());
   
   rptParagraph* pParagraph = new rptParagraph(rptStyleManager::GetHeadingStyle());
   *pChapter << pParagraph;

   *pParagraph << _T("[") << WBFL::LRFD::LrfdCw8th(_T("5.9.5.4.3b"),_T("5.9.3.4.3b")) << _T("] Creep of Girder Concrete : ") << symbol(DELTA) << RPT_STRESS(_T("pCD")) << rptNewLine;

   
   pParagraph = new rptParagraph;
   *pChapter << pParagraph;

   if ( spMode == pgsTypes::spmGross )
   {
      if (bIsAsymmetric)
      {
         *pParagraph << rptRcEquation(strImagePath + _T("Delta_fpcd_Gross_Asymmetric.png"), _T("\\Delta f_{cd} = -\\left(\\Delta f_{pSR} + \\Delta f_{pCR} + \\Delta f_{pR1}\\right)\\left(\\dfrac{A_{ps}}{A_g}\\right)\\left(1 + A_g\\dfrac{\\left(e_{psy}I_{yy} + e_{psx}I_{xy}\\right)e_{psy} + \\left(e_{psx}I_{xx} + e_{psy}I_{xy}\\right)e_{psx}}{I_{xx}I_{yy} - I_{xy}^2}\\right) - \\left(\\Delta f'_{cd} + \\Delta f''_{cd}\\right)"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         *pParagraph << rptRcEquation(strImagePath + _T("Delta_fpcd_Gross.png"), _T("\\Delta f_{cd} = -\\left(\\Delta f_{pSR} + \\Delta f_{pCR} + \\Delta f_{pR1}\\right)\\left(\\dfrac{A_{ps}}{A_g}\\right)\\left(1 + \\dfrac{A_g e_p^2}{I_g}\\right) - \\left(\\Delta f'_{cd} + \\Delta f''_{cd}\\right)"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }
   }
   else
   {
      if (bIsAsymmetric)
      {
         *pParagraph << rptRcEquation(strImagePath + _T("Delta_fpcd_Transformed_Asymmetric.png"), _T("\\Delta f_{cd} = -\\left(\\Delta f_{pSR} + \\Delta f_{pCR} + \\Delta f_{pR1}\\right)\\left(\\dfrac{A_{ps}}{A_{gt}}\\right)\\left(1 + A_{gt}\\dfrac{\\left(e_{psyt}I_{yyt} + e_{psxt}I_{xyt}\\right)e_{psyt} + \\left(e_{psxt}I_{xxt} + e_{psyt}I_{xyt}\\right)e_{psxt}}{I_{xxt}I_{yyt} - I_{xyt}^2}\\right) - \\left(\\Delta f'_{cd} + \\Delta f''_{cd}\\right)"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         *pParagraph << rptRcEquation(strImagePath + _T("Delta_fpcd_Transformed.png"), _T("\\Delta f_{cd} = -\\left(\\Delta f_{pSR} + \\Delta f_{pCR} + \\Delta f_{pR1}\\right)\\left(\\dfrac{A_{ps}}{A_{gt}}\\right)\\left(1 + \\dfrac{A_{gt}e_{pt}^2}{I_{gt}}\\right) - \\left(\\Delta f'_{cd} + \\Delta f''_{cd}\\right)"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }
   }

   
   if (0 < NtMax)
   {
      if (pStrands->GetTemporaryStrandUsage() != pgsTypes::ttsPretensioned)
      {
         if (pSpecEntry->GetSpecificationCriteria().GetEdition() < WBFL::LRFD::BDSManager::Edition::FourthEdition2007)
         {
            *pParagraph << rptRcEquation(strImagePath + _T("Delta_FpCD_PT.png"), _T("\\Delta f_{pCD} = \\dfrac{E_p}{E_{ci}}\\left(f_{cgp} + f_{pp}\\right)\\left[\\psi_b(t_f,t_i) - \\psi_b(t_d,t_i)\\right]K_{df} + \\dfrac{E_p}{E_c}\\left(\\Delta f_{cd} + \\Delta f_{ptr}\\right)\\psi_b(t_f,t_d)K_{df} \\ge 0.0"), rptRcEquation::DisplayType::Block) << rptNewLine;
         }
         else
         {
            *pParagraph << rptRcEquation(strImagePath + _T("Delta_FpCD_PT_2007.png"), _T("\\Delta f_{pCD} = \\dfrac{E_p}{E_{ci}}\\left(f_{cgp} + f_{pp}\\right)\\left[\\psi_b(t_f,t_i) - \\psi_b(t_d,t_i)\\right]K_{df} + \\dfrac{E_p}{E_c}\\left(\\Delta f_{cd} + \\Delta f_{ptr}\\right)\\psi_b(t_f,t_d)K_{df}"), rptRcEquation::DisplayType::Block) << rptNewLine;
         }
      }
      else
      {
         if (pSpecEntry->GetSpecificationCriteria().GetEdition() < WBFL::LRFD::BDSManager::Edition::FourthEdition2007)
         {
            *pParagraph << rptRcEquation(strImagePath + _T("Delta_FpCD_PS.png"), _T("\\Delta f_{pCD} = \\dfrac{E_p}{E_{ci}}f_{cgp}\\left[\\psi_b(t_f,t_i) - \\psi_b(t_d,t_i)\\right]K_{df} + \\dfrac{E_p}{E_c}\\left(\\Delta f_{cd} + \\Delta f_{ptr}\\right)\\psi_b(t_f,t_d)K_{df} \\ge 0.0"), rptRcEquation::DisplayType::Block) << rptNewLine;
         }
         else
         {
            *pParagraph << rptRcEquation(strImagePath + _T("Delta_FpCD_PS_2007.png"), _T("\\Delta f_{pCD} = \\dfrac{E_p}{E_{ci}}f_{cgp}\\left[\\psi_b(t_f,t_i) - \\psi_b(t_d,t_i)\\right]K_{df} + \\dfrac{E_p}{E_c}\\left(\\Delta f_{cd} + \\Delta f_{ptr}\\right)\\psi_b(t_f,t_d)K_{df}"), rptRcEquation::DisplayType::Block) << rptNewLine;
         }
      }
   }
   else
   {
      if (pSpecEntry->GetSpecificationCriteria().GetEdition() < WBFL::LRFD::BDSManager::Edition::FourthEdition2007)
      {
         *pParagraph << rptRcEquation(strImagePath + _T("Delta_FpCD.png"), _T("\\Delta f_{pCD} = \\dfrac{E_p}{E_{ci}}f_{cgp}\\left[\\psi_b(t_f,t_i) - \\psi_b(t_d,t_i)\\right]K_{df} + \\dfrac{E_p}{E_c}\\Delta f_{cd}\\psi_b(t_f,t_d)K_{df} \\ge 0.0"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         *pParagraph << rptRcEquation(strImagePath + _T("Delta_FpCD_2007.png"), _T("\\Delta f_{pCD} = \\dfrac{E_p}{E_{ci}}f_{cgp}\\left[\\psi_b(t_f,t_i) - \\psi_b(t_d,t_i)\\right]K_{df} + \\dfrac{E_p}{E_c}\\Delta f_{cd}\\psi_b(t_f,t_d)K_{df}"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }
   }


   // DELTA Fcd Table
   pParagraph = new rptParagraph(rptStyleManager::GetHeadingStyle());
   *pChapter << pParagraph;

   pParagraph = new rptParagraph;
   *pChapter << pParagraph;

   rptRcTable* pParamTable = rptStyleManager::CreateDefaultTable(5,_T(""));
   *pParagraph << pParamTable << rptNewLine;
   (*pParamTable)(0,0) << COLHDR(Sub2(_T("E"),_T("p")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
   (*pParamTable)(0,1) << COLHDR(Sub2(_T("E"),_T("c")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
   (*pParamTable)(0,2) << COLHDR(Sub2(_T("E"),_T("ci")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
   (*pParamTable)(0,3) << COLHDR(RPT_FC,rptStressUnitTag,pDisplayUnits->GetStressUnit());
   (*pParamTable)(0,4) << Sub2(_T("k"),_T("f"));

  // Typecast to our known type (eating own doggy food)
   std::shared_ptr<const WBFL::LRFD::RefinedLosses2005> ptl = std::dynamic_pointer_cast<const WBFL::LRFD::RefinedLosses2005>(pDetails->pLosses);
   if (!ptl)
   {
      ATLASSERT(false); // made a bad cast? Bail...
      return table;
   }

   (*pParamTable)(1,0) << table->mod_e.SetValue( ptl->GetEp() );
   (*pParamTable)(1,1) << table->mod_e.SetValue( ptl->GetEc() );
   (*pParamTable)(1,2) << table->mod_e.SetValue( ptl->GetEci() );
   (*pParamTable)(1,3) << table->stress.SetValue(ptl->GetFc());
   (*pParamTable)(1,4) << table->scalar.SetValue(ptl->GetGirderCreep()->GetKf());

   pParamTable = rptStyleManager::CreateDefaultTable(pSegmentData->GetSegmentMaterial(segmentKey)->Concrete.Type == pgsTypes::UHPC ?  6 : 5,_T(""));
   *pParagraph << pParamTable << rptNewLine;
   (*pParamTable)(0,0) << COLHDR(Sub2(_T("t"),_T("i")), rptTimeUnitTag, pDisplayUnits->GetWholeDaysUnit());
   (*pParamTable)(0,1) << COLHDR(Sub2(_T("t"),_T("d")), rptTimeUnitTag, pDisplayUnits->GetWholeDaysUnit());
   (*pParamTable)(0,2) << COLHDR(Sub2(_T("t"),_T("f")), rptTimeUnitTag, pDisplayUnits->GetWholeDaysUnit());

   table->time.ShowUnitTag(true);
   (*pParamTable)(0,3) << Sub2(_T("k"),_T("td")) << rptNewLine << _T("Initial to Final") << rptNewLine << _T("t = ") << table->time.SetValue(ptl->GetMaturityAtFinal());
   (*pParamTable)(0,4) << Sub2(_T("k"),_T("td")) << rptNewLine << _T("Deck Placement to Final") << rptNewLine << _T("t = ") << table->time.SetValue(ptl->GetMaturityDeckPlacementToFinal());
   table->time.ShowUnitTag(false);

   if (pSegmentData->GetSegmentMaterial(segmentKey)->Concrete.Type == pgsTypes::UHPC)
   {
      (*pParamTable)(0, 5) << Sub2(_T("k"), _T("l"));
   }

   (*pParamTable)(1,0) << table->time.SetValue( ptl->GetInitialAge() );
   (*pParamTable)(1,1) << table->time.SetValue( ptl->GetAgeAtDeckPlacement() );
   (*pParamTable)(1,2) << table->time.SetValue( ptl->GetFinalAge() );
   (*pParamTable)(1,3) << table->scalar.SetValue(ptl->GetGirderCreep()->GetKtd(ptl->GetMaturityAtFinal()));
   (*pParamTable)(1,4) << table->scalar.SetValue(ptl->GetGirderCreep()->GetKtd(ptl->GetMaturityDeckPlacementToFinal()));

   if (pSegmentData->GetSegmentMaterial(segmentKey)->Concrete.Type == pgsTypes::UHPC)
   {
      (*pParamTable)(1, 5) << table->scalar.SetValue(ptl->GetGirderCreep()->GetKl(ptl->GetAgeAtDeckPlacement()));
   }

   pParamTable = rptStyleManager::CreateDefaultTable(3,_T(""));
   *pParagraph << pParamTable << rptNewLine;
   (*pParamTable)(0,0) << Sub2(symbol(psi),_T("b")) << _T("(") << Sub2(_T("t"),_T("f")) << _T(",") << Sub2(_T("t"),_T("i")) << _T(")");
   (*pParamTable)(0,1) << Sub2(symbol(psi),_T("b")) << _T("(") << Sub2(_T("t"),_T("d")) << _T(",") << Sub2(_T("t"),_T("i")) << _T(")");
   (*pParamTable)(0,2) << Sub2(symbol(psi),_T("b")) << _T("(") << Sub2(_T("t"),_T("f")) << _T(",") << Sub2(_T("t"),_T("d")) << _T(")");

   (*pParamTable)(1,0) << table->creep.SetValue(ptl->GetGirderCreep()->GetCreepCoefficient(ptl->GetMaturityAtFinal(),ptl->GetInitialAge()));
   (*pParamTable)(1,1) << table->creep.SetValue(ptl->GetGirderCreep()->GetCreepCoefficient(ptl->GetMaturityAtDeckPlacement(),ptl->GetInitialAge()));
   (*pParamTable)(1,2) << table->creep.SetValue(ptl->GetGirderCreep()->GetCreepCoefficient(ptl->GetMaturityDeckPlacementToFinal(),ptl->GetAgeAtDeckPlacement()));

   if (bIsPrismatic)
   {
      rptRcTable* sectPropTable = rptStyleManager::CreateDefaultTable(bIsAsymmetric ? 4 : 2, _T(""));
      *pParagraph << sectPropTable << rptNewLine;

      GET_IFACE2(pBroker, IPointOfInterest, pPoi);
      PoiList vPoi;
      pPoi->GetPointsOfInterest(segmentKey, POI_5L | POI_RELEASED_SEGMENT, &vPoi);
      ATLASSERT(vPoi.size() == 1);
      const pgsPointOfInterest& poi(vPoi.front());
      Float64 Ag = pSectProp->GetAg(releaseIntervalIdx, poi);
      Float64 Ixx = pSectProp->GetIxx(releaseIntervalIdx, poi);

      if (bIsAsymmetric)
      {
         Float64 Iyy = pSectProp->GetIyy(releaseIntervalIdx, poi);
         Float64 Ixy = pSectProp->GetIxy(releaseIntervalIdx, poi);
         if (spMode == pgsTypes::spmGross)
         {
            (*sectPropTable)(0, 0) << COLHDR(Sub2(_T("A"), _T("g")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*sectPropTable)(0, 1) << COLHDR(Sub2(_T("I"), _T("xx")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*sectPropTable)(0, 2) << COLHDR(Sub2(_T("I"), _T("yy")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*sectPropTable)(0, 3) << COLHDR(Sub2(_T("I"), _T("xy")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
         }
         else
         {
            (*sectPropTable)(0, 0) << COLHDR(Sub2(_T("A"), _T("gt")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*sectPropTable)(0, 1) << COLHDR(Sub2(_T("I"), _T("xxt")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*sectPropTable)(0, 2) << COLHDR(Sub2(_T("I"), _T("yyt")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*sectPropTable)(0, 3) << COLHDR(Sub2(_T("I"), _T("xyt")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
         }

         (*sectPropTable)(1, 0) << table->area.SetValue(Ag);
         (*sectPropTable)(1, 1) << table->mom_inertia.SetValue(Ixx);
         (*sectPropTable)(1, 2) << table->mom_inertia.SetValue(Iyy);
         (*sectPropTable)(1, 3) << table->mom_inertia.SetValue(Ixy);
      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*sectPropTable)(0, 0) << COLHDR(Sub2(_T("A"), _T("g")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*sectPropTable)(0, 1) << COLHDR(Sub2(_T("I"), _T("g")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
         }
         else
         {
            (*sectPropTable)(0, 0) << COLHDR(Sub2(_T("A"), _T("gt")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*sectPropTable)(0, 1) << COLHDR(Sub2(_T("I"), _T("gt")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
         }

         (*sectPropTable)(1, 0) << table->area.SetValue(Ag);
         (*sectPropTable)(1, 1) << table->mom_inertia.SetValue(Ixx);
      }
   }

   
   *pParagraph << table << rptNewLine;

   ColumnIndexType col = 0;

   (*table)(0,col++) << COLHDR(_T("Location from")<<rptNewLine<<_T("Left Support"),rptLengthUnitTag,  pDisplayUnits->GetSpanLengthUnit() );

  if (spMode == pgsTypes::spmGross)
  {
     if (bIsPrismatic)
     {
        if (bIsAsymmetric)
        {
           (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psx")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psy")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
        }
        else
        {
           (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("ps")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
        }
     }
     else
     {
        if (bIsAsymmetric)
        {
           (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("g")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xx")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("yy")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xy")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psx")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psy")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
        }
        else
        {
           (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("g")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("g")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("ps")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
        }
     }
  }
  else
  {
     if (bIsPrismatic)
     {
        if (bIsAsymmetric)
        {
           (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psxt")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psyt")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
        }
        else
        {
           (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pst")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
        }
     }
     else
     {
        if (bIsAsymmetric)
        {
           (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("gt")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xxt")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("yyt")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xyt")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psxt")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psyt")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
        }
        else
        {
           (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("gt")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("gt")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
           (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pst")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
        }
     }
  }

  (*table)(0, col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pSR")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
  (*table)(0, col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pCR")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
  (*table)(0, col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pR1")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
  (*table)(0, col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("cd")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
   if ( 0 < NtMax &&  pStrands->GetTemporaryStrandUsage() != pgsTypes::ttsPretensioned )
   {
      (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pp")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   }

   if ( 0 < NtMax )
   {
      (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("ptr")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   }

   (*table)(0, col++) << Sub2(_T("K"), _T("df"));
   (*table)(0, col++) << COLHDR(RPT_STRESS(_T("cgp")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
   (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pCD")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );

   return table;
}

void CCreepAtFinalTable::AddRow(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,RowIndexType row,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
  // Typecast to our known type (eating own doggy food)
   std::shared_ptr<const WBFL::LRFD::RefinedLosses2005> ptl = std::dynamic_pointer_cast<const WBFL::LRFD::RefinedLosses2005>(pDetails->pLosses);
   if (!ptl)
   {
      ATLASSERT(false); // made a bad cast? Bail...
      return;
   }

   ColumnIndexType col = 1;
   RowIndexType rowOffset = GetNumberOfHeaderRows() - 1;

   if (m_bIsPrismatic)
   {
      if (m_bIsAsymmetric)
      {
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().X());
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().Y());
      }
      else
      {
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().Y());
      }
   }
   else
   {
      Float64 Ag, Ybg, Ixx, Iyy, Ixy;
      pDetails->pLosses->GetNetNoncompositeProperties(&Ag, &Ybg, &Ixx, &Iyy, &Ixy);
      if (m_bIsAsymmetric)
      {
         (*this)(row+rowOffset, col++) << area.SetValue(Ag);
         (*this)(row+rowOffset, col++) << mom_inertia.SetValue(Ixx);
         (*this)(row+rowOffset, col++) << mom_inertia.SetValue(Iyy);
         (*this)(row+rowOffset, col++) << mom_inertia.SetValue(Ixy);
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().X());
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().Y());
      }
      else
      {
         (*this)(row+rowOffset, col++) << area.SetValue(Ag);
         (*this)(row+rowOffset, col++) << mom_inertia.SetValue(Ixx);
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().Y());
      }
   }

   (*this)(row+rowOffset, col++) << stress.SetValue(ptl->ShrinkageLossBeforeDeckPlacement());
   (*this)(row+rowOffset, col++) << stress.SetValue(ptl->CreepLossBeforeDeckPlacement());
   (*this)(row+rowOffset, col++) << stress.SetValue(ptl->RelaxationLossBeforeDeckPlacement());

   (*this)(row+rowOffset, col++) << stress.SetValue(ptl->GetDeltaFcd());

   if ( 0 < m_NtMax && m_pStrands->GetTemporaryStrandUsage() != pgsTypes::ttsPretensioned )
   {
      (*this)(row+rowOffset,col++) << stress.SetValue( ptl->GetDeltaFpp() );
   }

   if ( 0 < m_NtMax )
   {
      (*this)(row+rowOffset,col++) << stress.SetValue( ptl->GetDeltaFptr() );
   }

   (*this)(row+rowOffset, col++) << scalar.SetValue(ptl->GetKdf());
   (*this)(row+rowOffset, col++) << stress.SetValue(pDetails->pLosses->GetElasticShortening().PermanentStrand_Fcgp());

   (*this)(row+rowOffset,col++) << stress.SetValue( ptl->CreepLossAfterDeckPlacement() );
}
