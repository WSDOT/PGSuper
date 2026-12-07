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

// EffectivePrestressTable.cpp : Implementation of CEffectivePrestressTable
#include "stdafx.h"
#include "Beams.h"
#include "EffectivePrestressTable.h"
#include <IFace\Bridge.h>
#include <IFace\Project.h>
#include <IFace\PrestressForce.h>
#include <IFace\AnalysisResults.h>
#include <IFace\Intervals.h>
#include <PsgLib\SpecLibraryEntry.h>
#include <PsgLib\GirderData.h>
#include <PsgLib\GirderLabel.h>
#include <PsgLib\LoadFactors.h>

#if defined _DEBUG
#include <IFace\PrestressForce.h>
#endif


CEffectivePrestressTable::CEffectivePrestressTable(ColumnIndexType NumColumns, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) :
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

   scalar.SetFormat( WBFL::System::NumericFormatTool::Format::Fixed );
   scalar.SetWidth(6); // -99.9
   scalar.SetPrecision(3);
   scalar.SetTolerance(1.0e-6);
}

CEffectivePrestressTable* CEffectivePrestressTable::PrepareTable(rptChapter* pChapter, std::shared_ptr<WBFL::EAF::Broker> pBroker, const CSegmentKey& segmentKey, const LOSSDETAILS* pDetails, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, Uint16 level)
{
   GET_IFACE2(pBroker, ILossParameters, pLossParameters);

   PrestressLossCriteria::LossMethodType loss_method = pLossParameters->GetLossMethod();

   GET_IFACE2(pBroker, ISegmentData, pSegmentData);
   const CStrandData* pStrands = pSegmentData->GetStrandData(segmentKey);
   bool bPTTempStrand = pStrands->GetTemporaryStrandUsage() != pgsTypes::ttsPretensioned ? true : false;
   bool bPCI_UHPC = pSegmentData->GetSegmentMaterial(segmentKey)->Concrete.Type == pgsTypes::PCI_UHPC ? true : false;

   bool bIgnoreInitialRelaxation = pDetails->pLosses->IgnoreInitialRelaxation();

   GET_IFACE2(pBroker, IStrandGeometry, pStrandGeom);
   StrandIndexType NtMax = pStrandGeom->GetMaxStrands(segmentKey, pgsTypes::Temporary);
   bool bTempStrands = (0 < NtMax ? true : false);

   // Create and configure the table
   ColumnIndexType numColumns = 12;

   if ( WBFL::LRFD::BDSManager::Edition::FourthEditionWith2009Interims <= WBFL::LRFD::BDSManager::GetEdition())
   {
      numColumns++;
   }

   if ( !bIgnoreInitialRelaxation )
   {
      numColumns++;
   }

   if (bPCI_UHPC)
   {
      numColumns++;
   }

   if ( bPTTempStrand )
   {
      numColumns++;
   }

   if ( bTempStrands )
   {
      numColumns++;
   }

   CEffectivePrestressTable* table = new CEffectivePrestressTable( numColumns, pDisplayUnits );
   rptStyleManager::ConfigureTable(table);

   table->m_bPCI_UHPC = bPCI_UHPC;
   table->m_bPTTempStrand = bPTTempStrand;
   table->m_bTempStrands = bTempStrands;
   table->m_bIgnoreInitialRelaxation = bIgnoreInitialRelaxation;

   std::_tstring strImagePath(rptStyleManager::GetImagePath());
   
   rptParagraph* pParagraph = new rptParagraph(rptStyleManager::GetHeadingStyle());
   *pChapter << pParagraph;

   pParagraph->SetName(_T("Effective Prestress"));
   *pParagraph << pParagraph->GetName() << rptNewLine;


   GET_IFACE2(pBroker,ILoadFactors,pLoadFactors);
   table->m_gLL_Fatigue = pLoadFactors->GetLoadFactors()->GetLLIMMax(WBFL::LRFD::BDSManager::GetEdition() < WBFL::LRFD::BDSManager::Edition::FourthEditionWith2009Interims ? pgsTypes::ServiceIA : pgsTypes::FatigueI);
   table->m_gLL_ServiceI   = pLoadFactors->GetLoadFactors()->GetLLIMMax(pgsTypes::ServiceI);
   table->m_gLL_ServiceIII = pLoadFactors->GetLoadFactors()->GetLLIMMax(pgsTypes::ServiceIII);

   std::_tostringstream os1;
   os1 << table->m_gLL_ServiceI;

   std::_tostringstream os3;
   os3 << table->m_gLL_ServiceIII;

   std::_tostringstream os2;
   os2 << table->m_gLL_Fatigue;

   pParagraph = new rptParagraph;
   *pChapter << pParagraph;
   *pParagraph << _T("Effective prestress listed is not adjusted to account for the gradual buildup of the strand force over the transfer length (5.9.4.3.1)") << rptNewLine;
   if (  loss_method == PrestressLossCriteria::LossMethodType::AASHTO_REFINED || loss_method == PrestressLossCriteria::LossMethodType::WSDOT_REFINED  )
   {
      // delta fpT. The image names and LaTeX are built the same way as the generator that renders the PNG backups
      // (LossEq_FpT[_R0][_AS][_PP][_TR])
      std::_tstring strName(_T("LossEq_FpT"));
      std::_tstring strLaTeX(_T("\\Delta f_{pT} = "));
      if ( !bIgnoreInitialRelaxation )
      {
         strName += _T("_R0");
         strLaTeX += _T("\\Delta f_{pR0} + ");
      }

      strLaTeX += _T("\\Delta f_{pES} + ");

      if (bPCI_UHPC)
      {
         strName += _T("_AS");
         strLaTeX += _T("\\Delta f_{pAS} + ");
      }

      if ( bPTTempStrand )
      {
         strName += _T("_PP");
         strLaTeX += _T("\\Delta f_{pp} + ");
      }

      if ( bTempStrands )
      {
         strName += _T("_TR");
         strLaTeX += _T("\\Delta f_{ptr} + ");
      }

      strLaTeX += _T("\\Delta f_{pLT} - \\Delta f_{pED} - \\Delta f_{pSIDL}");
      *pParagraph << rptRcEquation(strImagePath + strName + _T(".png"), strLaTeX, rptRcEquation::DisplayType::Block) << rptNewLine;

      // fpe, without live load and with live load for each limit state
      if (WBFL::LRFD::BDSManager::Edition::FourthEditionWith2009Interims <= WBFL::LRFD::BDSManager::GetEdition())
      {
         *pParagraph << rptRcEquation(strImagePath + _T("LossEq_Fpe.png"), _T("\\begin{aligned} f_{pe} &= f_{pj} - \\Delta f_{pT} \\\\ f_{pe} &= f_{pj} - \\Delta f_{pT} + \\gamma_{LL}\\Delta f_{pLL\\text{-}Design} \\text{ (Service I and Service III)} \\\\ f_{pe} &= f_{pj} - \\Delta f_{pT} + \\gamma_{LL}\\Delta f_{pLL\\text{-}Fatigue} \\text{ (Fatigue I)} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         *pParagraph << rptRcEquation(strImagePath + _T("LossEq_Fpe_Pre2009.png"), _T("\\begin{aligned} f_{pe} &= f_{pj} - \\Delta f_{pT} \\\\ f_{pe} &= f_{pj} - \\Delta f_{pT} + \\gamma_{LL}\\Delta f_{pLL} \\text{ (Service I, Service III and Service IA)} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
      }

      *pParagraph << Sub2(symbol(gamma), _T("LL")) << _T(" = ") << os1.str().c_str() << _T(" (") << GetLimitStateString(pgsTypes::ServiceI) << _T("), ")
                  << os3.str().c_str() << _T(" (") << GetLimitStateString(pgsTypes::ServiceIII) << _T("), ")
                  << os2.str().c_str() << _T(" (") << GetLimitStateString(WBFL::LRFD::BDSManager::GetEdition() < WBFL::LRFD::BDSManager::Edition::FourthEditionWith2009Interims ? pgsTypes::ServiceIA : pgsTypes::FatigueI) << _T(")") << rptNewLine;
   }
   else
   {
      *pParagraph << rptRcEquation(strImagePath + _T("EffectivePrestress_Approx.png"), _T("\\begin{aligned} f_{pe} &= f_{pj} - \\Delta f_{pT} + \\Delta f_{pED} + \\Delta f_{pSIDL} \\\\ f_{pe} &= f_{pj} - \\Delta f_{pT} + \\Delta f_{pED} + \\Delta f_{pSIDL} + \\Delta f_{pLL} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
   }

   ColumnIndexType col = 0;
   *pParagraph << table << rptNewLine;
   (*table)(0,col++) << COLHDR(_T("Location from")<<rptNewLine<<_T("Left Support"),rptLengthUnitTag,  pDisplayUnits->GetSpanLengthUnit() );
   (*table)(0,col++) << COLHDR(RPT_FPJ, rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   if ( !bIgnoreInitialRelaxation )
   {
      (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pR0")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   }

   (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pES")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );

   if (bPCI_UHPC)
   {
      (*table)(0, col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pAS")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
   }

   if ( bPTTempStrand )
   {
      (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pp")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   }

   if ( bTempStrands )
   {
      (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("ptr")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   }


   (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pLT")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pED")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pSIDL")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );

   (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pT")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0,col++) << COLHDR(RPT_FPE, rptStressUnitTag, pDisplayUnits->GetStressUnit() );

   if (WBFL::LRFD::BDSManager::GetEdition() < WBFL::LRFD::BDSManager::Edition::FourthEditionWith2009Interims)
   {
      (*table)(0, col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pLL")), rptStressUnitTag, pDisplayUnits->GetStressUnit());
   }
   else
   {
      (*table)(0, col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pLL")) << rptNewLine << _T("Design"), rptStressUnitTag, pDisplayUnits->GetStressUnit());
      (*table)(0, col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pLL")) << rptNewLine << _T("Fatigue"), rptStressUnitTag, pDisplayUnits->GetStressUnit());
   }

   (*table)(0,col++) << COLHDR(RPT_FPE << rptNewLine << _T("with Live Load") << rptNewLine << GetLimitStateString(pgsTypes::ServiceI), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0,col++) << COLHDR(RPT_FPE << rptNewLine << _T("with Live Load") << rptNewLine << GetLimitStateString(pgsTypes::ServiceIII), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0, col++) << COLHDR(RPT_FPE << rptNewLine << _T("with Live Load") << rptNewLine << GetLimitStateString(WBFL::LRFD::BDSManager::GetEdition() < WBFL::LRFD::BDSManager::Edition::FourthEditionWith2009Interims ? pgsTypes::ServiceIA : pgsTypes::FatigueI), rptStressUnitTag, pDisplayUnits->GetStressUnit());

   return table;
}

void CEffectivePrestressTable::AddRow(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,RowIndexType row,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
   ColumnIndexType col = 1;
   RowIndexType rowOffset = GetNumberOfHeaderRows() - 1;

   Float64 fpj = pDetails->pLosses->GetFpjPermanent();

   // Long Term Time Dependent Losses
   Float64 fpLT = pDetails->pLosses->TimeDependentLosses();   // LT = SR + CR + R1 + SD + CD + R2

   // Total Time Dependent Losses
   // Later, we will add elastic effects to this to get the total loss (delta_fpT from LRFD 5.9.3.1-1 (pre2017: 5.9.5.1))
   Float64 fpT  = pDetails->pLosses->PermanentStrand_Final(); // R0 + SR + CR + R1 + SD + CD + R2 = LT + R0

   Float64 fpR0   = pDetails->pLosses->PermanentStrand_RelaxationLossesBeforeTransfer(); // R0
   Float64 fpES   = pDetails->pLosses->PermanentStrand_ElasticShorteningLosses(); // ES
   Float64 fpED   = pDetails->pLosses->ElasticGainDueToDeckPlacement(true/*apply elastic gains reduction*/); // ED
   Float64 fpSIDL = pDetails->pLosses->ElasticGainDueToSIDL(true/*apply elastic gains reduction*/); // SIDL

   GET_IFACE2(pBroker, IIntervals, pIntervals);
   IntervalIndexType liveLoadIntervalIdx = pIntervals->GetLiveLoadInterval();

   GET_IFACE2(pBroker, IProductForces, pProductForces);
   pgsTypes::BridgeAnalysisType bat = pProductForces->GetBridgeAnalysisType(pgsTypes::Maximize);
   Float64 Mmin, MmaxDesign;
   pProductForces->GetLiveLoadMoment(liveLoadIntervalIdx, pgsTypes::lltDesign, poi, bat, true/*include impact*/, true/*include LLDF*/, &Mmin, &MmaxDesign);

   Float64 MmaxFatigue;
   if (WBFL::LRFD::BDSManager::GetEdition() < WBFL::LRFD::BDSManager::Edition::FourthEditionWith2009Interims)
   {
      MmaxFatigue = MmaxDesign;
   }
   else
   {
      pProductForces->GetLiveLoadMoment(liveLoadIntervalIdx, pgsTypes::lltFatigue, poi, bat, true/*include impact*/, true/*include LLDF*/, &Mmin, &MmaxFatigue);
   }

   GET_IFACE2(pBroker, ISpecification, pSpec);
   GET_IFACE2(pBroker, ILibrary, pLibrary);
   const SpecLibraryEntry* pSpecEntry = pLibrary->GetSpecEntry(pSpec->GetSpecification().c_str());
   const auto& prestress_loss_criteria = pSpecEntry->GetPrestressLossCriteria();
   Float64 K_liveload = prestress_loss_criteria.LiveLoadElasticGain;

   Float64 M_Design = K_liveload*MmaxDesign;
   Float64 M_Fatigue = K_liveload*MmaxFatigue;

   Float64 fpLL_Design = pDetails->pLosses->ElasticGainDueToLiveLoad(M_Design); // LL
   Float64 fpLL_Fatigue = pDetails->pLosses->ElasticGainDueToLiveLoad(M_Fatigue); // LL

   Float64 fpp = 0;
   if ( m_bPTTempStrand )
   {
      fpp = pDetails->pLosses->GetDeltaFpp();
   }

   Float64 fptr = 0;
   if ( m_bTempStrands )
   {
      fptr = pDetails->pLosses->GetDeltaFptr();
   }

   Float64 fpAS = 0;
   if (m_bPCI_UHPC)
   {
      const std::shared_ptr<const WBFL::LRFD::PCIUHPCLosses> pLosses = std::dynamic_pointer_cast<const WBFL::LRFD::PCIUHPCLosses>(pDetails->pLosses);
      ATLASSERT(pLosses.use_count() == pDetails->pLosses.use_count());
      fpAS = pLosses->PermanentStrand_AutogenousShrinkage();
   }


   // Add in elastic effects - this is now delta_fpT from LRFD 5.9.3.1-1 (pre2017: 5.9.5.1-1)
   fpT += fpES + fptr + fpp - fpED - fpSIDL;

   // Effective prestress is jacking minus total loss (which is total change in prestress)
   Float64 fpe = fpj - fpT;

#if defined _DEBUG
   GET_IFACE2(pBroker, IPretensionForce, pPrestressForce);
   IntervalIndexType intervalIdx = pIntervals->GetIntervalCount()-1;
   Float64 _fpe_ = pPrestressForce->GetEffectivePrestress(poi,pgsTypes::Permanent,intervalIdx,pgsTypes::End);
   ATLASSERT(IsEqual(fpe,_fpe_));
#endif

   // Fill up the table row+rowOffset
   (*this)(row+rowOffset,col++) << stress.SetValue(fpj);
   if ( !m_bIgnoreInitialRelaxation )
   {
      (*this)(row+rowOffset,col++) << stress.SetValue(fpR0);
   }
   
   (*this)(row+rowOffset,col++) << stress.SetValue(fpES);

   if (m_bPCI_UHPC)
   {
      (*this)(row + rowOffset, col++) << stress.SetValue(fpAS);
   }
   
   if ( m_bPTTempStrand )
   {
      (*this)(row+rowOffset,col++) << stress.SetValue(fpp);
   }
   
   if ( m_bTempStrands )
   {
      (*this)(row+rowOffset,col++) << stress.SetValue(fptr);
   }

   (*this)(row+rowOffset,col++) << stress.SetValue(fpLT);
   (*this)(row+rowOffset,col++) << stress.SetValue(fpED);
   (*this)(row+rowOffset,col++) << stress.SetValue(fpSIDL);

   (*this)(row+rowOffset,col++) << stress.SetValue(fpT);
   (*this)(row+rowOffset,col++) << stress.SetValue(fpe);


   if (WBFL::LRFD::BDSManager::GetEdition() < WBFL::LRFD::BDSManager::Edition::FourthEditionWith2009Interims)
   {
      (*this)(row+rowOffset, col++) << stress.SetValue(fpLL_Design);
   }
   else
   {
      (*this)(row+rowOffset, col++) << stress.SetValue(fpLL_Design);
      (*this)(row+rowOffset, col++) << stress.SetValue(fpLL_Fatigue);
   }
   (*this)(row+rowOffset, col++) << stress.SetValue(fpe + m_gLL_ServiceI*fpLL_Design);
   (*this)(row+rowOffset, col++) << stress.SetValue(fpe + m_gLL_ServiceIII*fpLL_Design);
   (*this)(row+rowOffset, col++) << stress.SetValue(fpe + m_gLL_Fatigue*fpLL_Fatigue);
}
