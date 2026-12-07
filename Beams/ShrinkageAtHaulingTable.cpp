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

// ShrinkageAtHaulingTable.cpp : Implementation of CShrinkageAtHaulingTable
#include "stdafx.h"
#include "Beams.h"
#include "ShrinkageAtHaulingTable.h"
#include <IFace\Bridge.h>
#include <IFace\Project.h>
#include <IFace\Intervals.h>
#include <IFace/PointOfInterest.h>

#include <PsgLib\SpecLibraryEntry.h>
#include <psgLib/SpecificationCriteria.h>
#include <PsgLib\GirderMaterial.h>


CShrinkageAtHaulingTable::CShrinkageAtHaulingTable(ColumnIndexType NumColumns, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) :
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
   scalar.SetWidth(6);
   scalar.SetPrecision(3);

   strain.SetFormat( WBFL::System::NumericFormatTool::Format::Automatic );
   strain.SetWidth(6);
   strain.SetPrecision(3);
}

CShrinkageAtHaulingTable* CShrinkageAtHaulingTable::PrepareTable(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,bool bTemporaryStrands,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
   GET_IFACE2(pBroker,ISpecification,pSpec);
   std::_tstring strSpecName = pSpec->GetSpecification();

   GET_IFACE2(pBroker,ILibrary,pLib);
   const SpecLibraryEntry* pSpecEntry = pLib->GetSpecEntry( strSpecName.c_str() );

   GET_IFACE2(pBroker,ISectionProperties,pSectProp);
   pgsTypes::SectionPropertyMode spMode = pSectProp->GetSectionPropertiesMode();

   GET_IFACE2(pBroker, IIntervals, pIntervals);
   IntervalIndexType releaseIntervalIdx = pIntervals->GetPrestressReleaseInterval(segmentKey);

   GET_IFACE2(pBroker, IGirder, pGirder);
   bool bIsPrismatic = pGirder->IsPrismatic(releaseIntervalIdx, segmentKey);

   GET_IFACE2(pBroker, IBridge, pBridge);
   bool bIsAsymmetric = pBridge->HasAsymmetricGirders() || pBridge->HasAsymmetricPrestressing() ? true : false;

   GET_IFACE2(pBroker, ISegmentData, pSegmentData);

   // Create and configure the table
   ColumnIndexType numColumns = 3; // location, location, Aps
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
         numColumns += 6; // Ag, Ixx, Ixy, Ixy, epsx, epsy
      }
      else
      {
         numColumns += 3; // Ag, Ig, eps
      }
   }

   // permanent strands
   if (bIsAsymmetric)
   {
      numColumns += 4; // epx, epy, Kih, dfpSRH
   }
   else
   {
      numColumns += 3; // ep, Kih, dfpSRH
   }

   if ( bTemporaryStrands )
   {
      if (bIsAsymmetric)
      {
         numColumns += 4; // epx, epy, Kih, dfpSRH
      }
      else
      {
         numColumns += 3; // ep, Kih, dfpSRH
      }
   }

   CShrinkageAtHaulingTable* table = new CShrinkageAtHaulingTable( numColumns, pDisplayUnits );
   rptStyleManager::ConfigureTable(table);

   table->m_bTemporaryStrands = bTemporaryStrands;
   table->m_bIsPrismatic = bIsPrismatic;
   table->m_bIsAsymmetric = bIsAsymmetric;


   std::_tstring strImagePath(rptStyleManager::GetImagePath());
   
   rptParagraph* pParagraph = new rptParagraph(rptStyleManager::GetHeadingStyle());
   *pChapter << pParagraph;
   *pParagraph << _T("[") << WBFL::LRFD::LrfdCw8th(_T("5.9.5.4.2a"),_T("5.9.3.4.2a")) << _T("] Shrinkage of Girder Concrete : ") << symbol(DELTA) << RPT_STRESS(_T("pSRH")) << rptNewLine;

   pParagraph = new rptParagraph;
   *pChapter << pParagraph;

   *pParagraph << rptRcEquation(strImagePath + _T("Delta_fpSRH.png"), _T("\\Delta f_{pSRH} = \\varepsilon_{bih}E_p K_{ih}"), rptRcEquation::DisplayType::Block) << rptNewLine;

   if (bIsAsymmetric)
   {
      if (spMode == pgsTypes::spmGross)
      {
         *pParagraph << rptRcEquation(strImagePath + _T("Kih_Gross_Asymmetric.png"), _T("\\begin{aligned} K_{ih}\\text{ (Permanent Strands)} &= \\dfrac{1}{1 + \\dfrac{E_p}{E_{ci}}\\dfrac{A_{ps}}{A_g}\\left(1 + A_g\\dfrac{\\left(e_{psy}I_{yy} + e_{psx}I_{xy}\\right)e_{py} + \\left(e_{psx}I_{xx} + e_{psy}I_{xy}\\right)e_{px}}{I_{xx}I_{yy} - I_{xy}^2}\\right)\\left[1 + 0.7\\psi_b(t_f,t_i)\\right]} \\\\ K_{ih}\\text{ (Temporary Strands)} &= \\dfrac{1}{1 + \\dfrac{E_p}{E_{ci}}\\dfrac{A_{ps}}{A_g}\\left(1 + A_g\\dfrac{\\left(e_{psy}I_{yy} + e_{psx}I_{xy}\\right)e_{ty} + \\left(e_{psx}I_{xx} + e_{psy}I_{xy}\\right)e_{tx}}{I_{xx}I_{yy} - I_{xy}^2}\\right)\\left[1 + 0.7\\psi_b(t_f,t_i)\\right]} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         *pParagraph << rptRcEquation(strImagePath + _T("Kih_Transformed_Asymmetric.png"), _T("\\begin{aligned} K_{ih}\\text{ (Permanent Strands)} &= \\dfrac{1}{1 + \\dfrac{E_p}{E_{ci}}\\dfrac{A_{ps}}{A_n}\\left(1 + A_{gn}\\dfrac{\\left(e_{psyn}I_{yyn} + e_{psxn}I_{xyn}\\right)e_{pyn} + \\left(e_{psxn}I_{xxn} + e_{psyn}I_{xyn}\\right)e_{pxn}}{I_{xxn}I_{yyn} - I_{xyn}^2}\\right)\\left[1 + 0.7\\psi_b(t_f,t_i)\\right]} \\\\ K_{ih}\\text{ (Temporary Strands)} &= \\dfrac{1}{1 + \\dfrac{E_p}{E_{ci}}\\dfrac{A_{ps}}{A_{gn}}\\left(1 + A_{gn}\\dfrac{\\left(e_{psyn}I_{yyn} + e_{psxn}I_{xyn}\\right)e_{tyn} + \\left(e_{psxn}I_{xxn} + e_{psyn}I_{xyn}\\right)e_{txn}}{I_{xxn}I_{yyn} - I_{xyn}^2}\\right)\\left[1 + 0.7\\psi_b(t_f,t_i)\\right]} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }
   }
   else
   {
      if (spMode == pgsTypes::spmGross)
      {
         *pParagraph << rptRcEquation(strImagePath + _T("Kih_Gross.png"), _T("\\begin{aligned} K_{ih}\\text{ (Permanent Strands)} &= \\dfrac{1}{1 + \\dfrac{E_p}{E_{ci}}\\dfrac{A_{ps}}{A_g}\\left(1 + \\dfrac{A_g e_{ps}e_p}{I_g}\\right)\\left[1 + 0.7\\psi_b(t_f,t_i)\\right]} \\\\ K_{ih}\\text{ (Temporary Strands)} &= \\dfrac{1}{1 + \\dfrac{E_p}{E_{ci}}\\dfrac{A_{ps}}{A_g}\\left(1 + \\dfrac{A_g e_{ps}e_t}{I_g}\\right)\\left[1 + 0.7\\psi_b(t_f,t_i)\\right]} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         *pParagraph << rptRcEquation(strImagePath + _T("Kih_Transformed.png"), _T("\\begin{aligned} K_{ih}\\text{ (Permanent Strands)} &= \\dfrac{1}{1 + \\dfrac{E_p}{E_{ci}}\\dfrac{A_{ps}}{A_n}\\left(1 + \\dfrac{A_n e_{psn}e_{pn}}{I_n}\\right)\\left[1 + 0.7\\psi_b(t_f,t_i)\\right]} \\\\ K_{ih}\\text{ (Temporary Strands)} &= \\dfrac{1}{1 + \\dfrac{E_p}{E_{ci}}\\dfrac{A_{ps}}{A_{gn}}\\left(1 + \\dfrac{A_{gn}e_{psn}e_{tn}}{I_{gn}}\\right)\\left[1 + 0.7\\psi_b(t_f,t_i)\\right]} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }
   }

   if (pSegmentData->GetSegmentMaterial(segmentKey)->Concrete.Type == pgsTypes::PCI_UHPC)
   {
      if (pSegmentData->GetSegmentMaterial(segmentKey)->Concrete.bPCTT)
         *pParagraph << rptRcEquation(strImagePath + _T("CreepShrinkageAtHauling_PCI_UHPC_PCTT.png"), _T("\\begin{aligned} \\varepsilon_{bih} &= 0 \\\\ \\psi_b(t_f,t_i) &= 1.2K_1K_2k_{vs}k_{hc}k_f k_{td}t_i^{-0.118} \\text{ where } k_{td} = k_{td}(t = t_f) \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
      else
         *pParagraph << rptRcEquation(strImagePath + _T("CreepShrinkageAtHauling_PCI_UHPC.png"), _T("\\begin{aligned} \\varepsilon_{bih} &= K_1K_2k_{vs}k_{hs}k_f k_{td}0.30 \\times 10^{-3} \\text{ where } k_{td} = k_{td}(t = t_h) \\\\ \\psi_b(t_f,t_i) &= 1.2K_1K_2k_{vs}k_{hc}k_f k_{td}t_i^{-0.118} \\text{ where } k_{td} = k_{td}(t = t_f) \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;

      *pParagraph << rptRcEquation(strImagePath + _T("PCI_UHPC_Factors.png"), _T("\\begin{aligned} k_s &= 1.0 \\\\ k_{hc} &= 1.0 \\\\ k_{hs} &= 1.0 \\\\ k_f &= 1.0 \\\\ k_{td} &= \\dfrac{t}{12\\left(\\dfrac{100 - 4f'_{ci}}{f'_{ci} + 20}\\right) + t} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
   }
   else if (pSegmentData->GetSegmentMaterial(segmentKey)->Concrete.Type == pgsTypes::UHPC)
   {
      *pParagraph << rptRcEquation(strImagePath + _T("CreepShrinkageAtHauling_UHPC.png"), _T("\\begin{aligned} \\varepsilon_{bih} &= K_1K_2 0.6 \\times 10^{-3}k_s k_{hs}k_f k_{td} \\text{ where } k_{td} = k_{td}(t = t_h) \\\\ \\psi_b(t_f,t_i) &= 1.2K_1K_2k_s k_{hc}k_f k_{td}k_l \\text{ where } k_{td} = k_{td}(t = t_f) \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
      *pParagraph << rptRcEquation(strImagePath + _T("UHPC_Factors.png"), _T("\\begin{aligned} k_s &= 1.0 \\\\ k_{hc} &= 1.12 - 0.0024H \\\\ k_{hs} &= 1.5 - 0.01H \\\\ k_f &= \\dfrac{18}{1.5f'_{ci} - 3} \\\\ k_{td} &= \\dfrac{t}{\\left(\\dfrac{300}{f'_{ci} + 30}\\right) + 0.8t^{0.98}} \\\\ k_l &= \\begin{cases} 1.0 & \\text{if } t_i < 7.0 \\text{ days} \\\\ \\left(t_i - 6\\right)^{-0.15} \\ge 0.5 & \\text{if } t_i \\ge 7.0 \\text{ days} \\end{cases} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
   }
   else
   {
      *pParagraph << rptRcEquation(strImagePath + _T("CreepShrinkageAtHauling.png"), _T("\\begin{aligned} \\varepsilon_{bih} &= K_1K_2k_{vs}k_{hs}k_f k_{td}0.48 \\times 10^{-3} \\text{ where } k_{td} = k_{td}(t = t_h) \\\\ \\psi_b(t_f,t_i) &= 1.9K_1K_2k_{vs}k_{hc}k_f k_{td}t_i^{-0.118} \\text{ where } k_{td} = k_{td}(t = t_f) \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;

      if ( pSpecEntry->GetSpecificationCriteria().GetEdition() <= WBFL::LRFD::BDSManager::Edition::ThirdEditionWith2005Interims )
      {
         if (IS_SI_UNITS(pDisplayUnits))
         {
            *pParagraph << rptRcEquation(strImagePath + _T("KvsEqn-SI.png"), _T("k_{vs} = 1.45 - 0.05\\left(V/S\\right) \\ge 1.0"), rptRcEquation::DisplayType::Block) << rptNewLine;
         }
         else
         {
            *pParagraph << rptRcEquation(strImagePath + _T("KvsEqn-US.png"), _T("k_{vs} = 1.45 - 0.13\\left(V/S\\right) \\ge 1.0"), rptRcEquation::DisplayType::Block) << rptNewLine;
         }
      }
      else if ( pSpecEntry->GetSpecificationCriteria().GetEdition() == WBFL::LRFD::BDSManager::Edition::ThirdEditionWith2006Interims )
      {
         if (IS_SI_UNITS(pDisplayUnits))
         {
            *pParagraph << rptRcEquation(strImagePath + _T("KvsEqn2006-SI.png"), _T("k_{vs} = 1.45 - 0.05\\left(V/S\\right) \\ge 0.0"), rptRcEquation::DisplayType::Block) << rptNewLine;
         }
         else
         {
            *pParagraph << rptRcEquation(strImagePath + _T("KvsEqn2006-US.png"), _T("k_{vs} = 1.45 - 0.13\\left(V/S\\right) \\ge 0.0"), rptRcEquation::DisplayType::Block) << rptNewLine;
         }
      }
      else
      {
         if (IS_SI_UNITS(pDisplayUnits))
         {
            *pParagraph << rptRcEquation(strImagePath + _T("KvsEqn2007-SI.png"), _T("k_s = 1.45 - 0.05\\left(V/S\\right) \\ge 1.0"), rptRcEquation::DisplayType::Block) << rptNewLine;
         }
         else
         {
            *pParagraph << rptRcEquation(strImagePath + _T("KvsEqn2007-US.png"), _T("k_s = 1.45 - 0.13\\left(V/S\\right) \\ge 1.0"), rptRcEquation::DisplayType::Block) << rptNewLine;
         }
      }

      *pParagraph << rptRcEquation(strImagePath + _T("HumidityFactor.png"), _T("\\begin{aligned} k_{hs} &= 2.00 - 0.014H \\\\ k_{hc} &= 1.56 - 0.008H \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
      if ( IS_SI_UNITS(pDisplayUnits) )
      {
         ATLASSERT( pSpecEntry->GetSpecificationCriteria().GetEdition() < WBFL::LRFD::BDSManager::Edition::SeventhEditionWith2015Interims );
         *pParagraph << rptRcEquation(strImagePath + _T("ConcreteFactors_SI.png"), _T("\\begin{aligned} k_f &= \\dfrac{35}{7 + f'_{ci}} \\\\ k_{td} &= \\dfrac{t}{61 - 0.58f'_{ci} + t} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         if ( pSpecEntry->GetSpecificationCriteria().GetEdition() < WBFL::LRFD::BDSManager::Edition::SeventhEditionWith2015Interims )
         {
            *pParagraph << rptRcEquation(strImagePath + _T("ConcreteFactors_US.png"), _T("\\begin{aligned} k_f &= \\dfrac{5}{1 + f'_{ci}} \\\\ k_{td} &= \\dfrac{t}{61 - 4f'_{ci} + t} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
         }
         else
         {
            *pParagraph << rptRcEquation(strImagePath + _T("ConcreteFactors_US2015.png"), _T("\\begin{aligned} k_f &= \\dfrac{5}{1 + f'_{ci}} \\\\ k_{td} &= \\dfrac{t}{12\\left(\\dfrac{100 - 4f'_{ci}}{f'_{ci} + 20}\\right) + t} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
         }
      }
   }

  // Typecast to our known type (eating own doggy food)
   std::shared_ptr<const WBFL::LRFD::RefinedLosses2005> ptl = std::dynamic_pointer_cast<const WBFL::LRFD::RefinedLosses2005>(pDetails->pLosses);
   if (!ptl)
   {
      ATLASSERT(false); // made a bad cast? Bail...
      return table; // so we don't crash
   }

   if ( ptl->AdjustShrinkageStrain() )
   {
      // LRFD 5.4.2.3.3
      // If the concrete is exposed to drying before 5 days of curing have elapsed,
      // the shrinkage as determined in Eq 5.4.2.3.3-1 should be increased by 20%
      *pParagraph << _T("Girder is exposed to drying before 5 days of curing have elapsed, the shrinkage strain has been increased by 20% (LRFD 5.4.2.3.3)") << rptNewLine;
   }

   RowIndexType row = 0;
   ColumnIndexType col = 0;

   // parameters for calculations (two tables to keep the width printable)
   rptRcTable* paraTable = rptStyleManager::CreateDefaultTable(6,_T(""));
   *pParagraph << paraTable << rptNewLine;
   (*paraTable)(row, col++) << _T("H") << rptNewLine << _T("(%)");
   (*paraTable)(row, col++) << COLHDR(_T("V/S"),rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit() );
   (*paraTable)(row, col++) << COLHDR(RPT_FCI,rptStressUnitTag,pDisplayUnits->GetStressUnit());
   (*paraTable)(row, col++) << COLHDR(Sub2(_T("t"),_T("i")),rptTimeUnitTag,pDisplayUnits->GetWholeDaysUnit());
   (*paraTable)(row, col++) << COLHDR(Sub2(_T("t"),_T("h")),rptTimeUnitTag,pDisplayUnits->GetWholeDaysUnit());
   (*paraTable)(row, col++) << COLHDR(Sub2(_T("t"),_T("f")),rptTimeUnitTag,pDisplayUnits->GetWholeDaysUnit());

   row++;
   col = 0;
   (*paraTable)(row, col++) << ptl->GetRelHumidity();
   (*paraTable)(row, col++) << table->ecc.SetValue(ptl->GetGirderCreep()->GetVolume()/ptl->GetGirderCreep()->GetSurfaceArea());
   (*paraTable)(row, col++) << table->stress.SetValue(ptl->GetFci());
   (*paraTable)(row, col++) << table->time.SetValue(ptl->GetInitialAge());
   (*paraTable)(row, col++) << table->time.SetValue(ptl->GetAgeAtHauling());
   (*paraTable)(row, col++) << table->time.SetValue(ptl->GetFinalAge());

   paraTable = rptStyleManager::CreateDefaultTable(8,_T(""));
   *pParagraph << paraTable << rptNewLine;
   paraTable->SetNumberOfHeaderRows(2);
   paraTable->SetRowSpan(0,0,2);
   (*paraTable)(0,0) << COLHDR(Sub2(_T("E"),_T("p")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
   paraTable->SetRowSpan(0,1,2);
   (*paraTable)(0,1) << COLHDR(Sub2(_T("E"),_T("ci")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
   paraTable->SetColumnSpan(0,2,3);
   (*paraTable)(0,2) << _T("Shrinkage");
   (*paraTable)(1,2) << Sub2(_T("K"),_T("1"));
   (*paraTable)(1,3) << Sub2(_T("K"),_T("2"));
   (*paraTable)(1,4) << Sub2(symbol(epsilon),_T("bih")) << _T("x 1000");
   paraTable->SetColumnSpan(0,5,3);
   (*paraTable)(0,5) << _T("Creep");
   (*paraTable)(1,5) << Sub2(_T("K"),_T("1"));
   (*paraTable)(1,6) << Sub2(_T("K"),_T("2"));
   (*paraTable)(1,7) << Sub2(symbol(psi),_T("b")) << _T("(") << Sub2(_T("t"),_T("f")) << _T(",") << Sub2(_T("t"),_T("i")) << _T(")");

   (*paraTable)(2,0) << table->mod_e.SetValue(ptl->GetEp());
   (*paraTable)(2,1) << table->mod_e.SetValue(ptl->GetEci());
   (*paraTable)(2,2) << ptl->GetGdrK1Shrinkage();
   (*paraTable)(2,3) << ptl->GetGdrK2Shrinkage();
   (*paraTable)(2,4) << table->strain.SetValue(ptl->Get_ebih() * 1000);
   (*paraTable)(2,5) << ptl->GetGirderCreep()->GetK1();
   (*paraTable)(2,6) << ptl->GetGirderCreep()->GetK2();
   (*paraTable)(2,7) << table->creep.SetValue(ptl->GetGirderCreep()->GetCreepCoefficient(ptl->GetMaturityAtFinal(),ptl->GetInitialAge()));


   // intermediate results
   paraTable = rptStyleManager::CreateDefaultTable(pSegmentData->GetSegmentMaterial(segmentKey)->Concrete.Type == pgsTypes::UHPC ? 7 : 6,_T(""));
   *pParagraph << paraTable << rptNewLine;

   if (WBFL::LRFD::BDSManager::Edition::FourthEdition2007 <= pSpecEntry->GetSpecificationCriteria().GetEdition())
   {
      (*paraTable)(0, 0) << Sub2(_T("k"), _T("s"));
   }
   else
   {
      (*paraTable)(0, 0) << Sub2(_T("k"), _T("vs"));
   }

   (*paraTable)(0,1) << Sub2(_T("k"),_T("hs"));
   (*paraTable)(0,2) << Sub2(_T("k"),_T("hc"));
   (*paraTable)(0,3) << Sub2(_T("k"),_T("f"));

   table->time.ShowUnitTag(true);
   (*paraTable)(0,4) << Sub2(_T("k"),_T("td")) << rptNewLine << _T("Initial to Hauling") << rptNewLine << _T("t = ") << table->time.SetValue(ptl->GetMaturityAtHauling());
   (*paraTable)(0,5) << Sub2(_T("k"),_T("td")) << rptNewLine << _T("Initial to Final") << rptNewLine << _T("t = ") << table->time.SetValue(ptl->GetMaturityAtFinal());
   table->time.ShowUnitTag(false);

   if (pSegmentData->GetSegmentMaterial(segmentKey)->Concrete.Type == pgsTypes::UHPC)
   {
      (*paraTable)(0, 6) << Sub2(_T("k"), _T("l"));
   }

   (*paraTable)(1,0) << table->scalar.SetValue(ptl->GetGirderCreep()->GetKvs());
   (*paraTable)(1,1) << table->scalar.SetValue(ptl->Getkhs_Girder());
   (*paraTable)(1,2) << table->scalar.SetValue(ptl->GetGirderCreep()->GetKhc());
   (*paraTable)(1,3) << table->scalar.SetValue(ptl->GetGirderCreep()->GetKf());
   (*paraTable)(1,4) << table->scalar.SetValue(ptl->GetGirderCreep()->GetKtd(ptl->GetMaturityAtHauling()));
   (*paraTable)(1,5) << table->scalar.SetValue(ptl->GetGirderCreep()->GetKtd(ptl->GetMaturityAtFinal()));

   if (pSegmentData->GetSegmentMaterial(segmentKey)->Concrete.Type == pgsTypes::UHPC)
   {
      (*paraTable)(1, 6) << table->scalar.SetValue(ptl->GetGirderCreep()->GetKl(ptl->GetInitialAge()));
   }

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
         (*sectPropTable)(0, 0) << COLHDR(Sub2(_T("A"), _T("g")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
         (*sectPropTable)(0, 1) << COLHDR(Sub2(_T("I"), _T("xx")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
         (*sectPropTable)(0, 2) << COLHDR(Sub2(_T("I"), _T("yy")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
         (*sectPropTable)(0, 3) << COLHDR(Sub2(_T("I"), _T("xy")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());

         (*sectPropTable)(1, 0) << table->area.SetValue(Ag);
         (*sectPropTable)(1, 1) << table->mom_inertia.SetValue(Ixx);
         (*sectPropTable)(1, 2) << table->mom_inertia.SetValue(Iyy);
         (*sectPropTable)(1, 3) << table->mom_inertia.SetValue(Ixy);
      }
      else
      {
         (*sectPropTable)(0, 0) << COLHDR(Sub2(_T("A"), _T("g")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
         (*sectPropTable)(0, 1) << COLHDR(Sub2(_T("I"), _T("g")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());

         (*sectPropTable)(1, 0) << table->area.SetValue(Ag);
         (*sectPropTable)(1, 1) << table->mom_inertia.SetValue(Ixx);
      }
   }

   // shrinkage loss   
   *pParagraph << table << rptNewLine;

   col = 0;
   (*table)(0,col++) << COLHDR(_T("Location from")<<rptNewLine<<_T("End of Girder"),rptLengthUnitTag,  pDisplayUnits->GetSpanLengthUnit() );
   (*table)(0,col++) << COLHDR(_T("Location from")<<rptNewLine<<_T("Left Support"),rptLengthUnitTag,  pDisplayUnits->GetSpanLengthUnit() );
   (*table)(0,col++) << COLHDR(Sub2(_T("A"),_T("ps")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());

   if (bIsPrismatic)
   {
      if (bIsAsymmetric)
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psx")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psy")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psxn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psyn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("ps")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
   }
   else
   {
      if (bIsAsymmetric)
      {
         if (spMode == pgsTypes::spmGross)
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
            (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("n")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xxn")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("yyn")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xyn")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psxn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psyn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("g")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("g")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("ps")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("n")), rptAreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("n")), rptLength4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
   }

   if (bTemporaryStrands)
   {
      table->SetNumberOfHeaderRows(2);

      for (ColumnIndexType c = 0; c < col; c++)
      {
         table->SetRowSpan(0, c, 2);
      }

      table->SetColumnSpan(0, col, bIsAsymmetric ? 4 : 3);
      (*table)(0, col) << _T("Permanent Strands");

      if (bIsAsymmetric)
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("px")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("py")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("pxn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("pyn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("p")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("pn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }

      (*table)(1, col++) << Sub2(_T("K"), _T("ih"));
      (*table)(1, col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pSRH")), rptStressUnitTag, pDisplayUnits->GetStressUnit());



      table->SetColumnSpan(0, col, bIsAsymmetric ? 4 : 3);
      (*table)(0, col) << _T("Temporary Strands");

      if (bIsAsymmetric)
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("tx")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("ty")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("txn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("tyn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("t")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("tn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }

      (*table)(1,col++) << Sub2(_T("K"),_T("ih"));
      (*table)(1,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pSRH")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   }
   else
   {
      if (bIsAsymmetric)
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("px")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("py")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pxn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pyn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("p")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pn")), rptLengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }

      (*table)(0,col++) << Sub2(_T("K"),_T("ih"));
      (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pSRH")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   }

   return table;
}

void CShrinkageAtHaulingTable::AddRow(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,RowIndexType row,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
   RowIndexType rowOffset = GetNumberOfHeaderRows()-1;

   // Typecast to our known type (eating own doggy food)
   std::shared_ptr<const WBFL::LRFD::RefinedLosses2005> ptl = std::dynamic_pointer_cast<const WBFL::LRFD::RefinedLosses2005>(pDetails->pLosses);
   if (!ptl)
   {
      ATLASSERT(false); // made a bad cast? Bail...
      return;
   }

   Float64 Aps = pDetails->pLosses->GetApsPermanent();
   if ( pDetails->pLosses->GetTempStrandUsage() == WBFL::LRFD::Losses::TempStrandUsage::Pretensioned ||
        pDetails->pLosses->GetTempStrandUsage() == WBFL::LRFD::Losses::TempStrandUsage::PTBeforeLifting )
   {
      Aps += pDetails->pLosses->GetApsTemporary();
   }

   ColumnIndexType col = 2;
   (*this)(row+rowOffset,col++) << area.SetValue(Aps);


   Float64 An, Ybn, Ixxn, Iyyn, Ixyn;
   pDetails->pLosses->GetNetNoncompositeProperties(&An, &Ybn, &Ixxn, &Iyyn, &Ixyn);

   if (m_bIsPrismatic)
   {
      if (m_bIsAsymmetric)
      {
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccpgFinal().X());
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccpgFinal().Y());
      }
      else
      {
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccpgFinal().Y());
      }
   }
   else
   {
      if (m_bIsAsymmetric)
      {
         (*this)(row + rowOffset, col++) << area.SetValue(An);
         (*this)(row + rowOffset, col++) << mom_inertia.SetValue(Ixxn);
         (*this)(row + rowOffset, col++) << mom_inertia.SetValue(Iyyn);
         (*this)(row + rowOffset, col++) << mom_inertia.SetValue(Ixyn);
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccpgFinal().X());
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccpgFinal().Y());
      }
      else
      {
         (*this)(row + rowOffset, col++) << area.SetValue(An);
         (*this)(row + rowOffset, col++) << mom_inertia.SetValue(Ixxn);
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccpgFinal().Y());
      }
   }

   if (m_bIsAsymmetric)
   {
      (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().X());
   }
   (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().Y());
   (*this)(row+rowOffset,col++) << scalar.SetValue(ptl->GetPermanentStrandKih());
   (*this)(row+rowOffset,col++) << stress.SetValue( ptl->PermanentStrand_ShrinkageLossAtShipping() );
   
   if (m_bTemporaryStrands )
   {
      if (m_bIsAsymmetric)
      {
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccTemporary().X());
      }
      (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccTemporary().Y());
      (*this)(row+rowOffset,col++) << scalar.SetValue(ptl->GetTemporaryStrandKih());
      (*this)(row+rowOffset,col++) << stress.SetValue( ptl->TemporaryStrand_ShrinkageLossAtShipping() );
   }
}
