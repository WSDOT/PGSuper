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

// TotalPrestressLossTable.cpp : Implementation of CTotalPrestressLossTable
#include "stdafx.h"
#include "Beams.h"
#include "TotalPrestressLossTable.h"
#include <IFace\Bridge.h>
#include <IFace\Project.h>
#include <IFace\PrestressForce.h>
#include <IFace\InterfaceShearRequirements.h>
#include <IFace\Intervals.h>

#include <PsgLib\SpecLibraryEntry.h>
#include <psgLib/StrandData.h>
#include <PsgLib\GirderMaterial.h>

CTotalPrestressLossTable::CTotalPrestressLossTable(ColumnIndexType NumColumns, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) :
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

   scalar.SetFormat( WBFL::System::NumericFormatTool::Format::Fixed );
   scalar.SetWidth(6); // -99.9
   scalar.SetPrecision(1);
   scalar.SetTolerance(1.0e-6);
}

CTotalPrestressLossTable* CTotalPrestressLossTable::PrepareTable(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
   GET_IFACE2(pBroker,ISegmentData,pSegmentData);
   const CStrandData* pStrands = pSegmentData->GetStrandData(segmentKey);

   bool bIgnoreInitialRelaxation = pDetails->pLosses->IgnoreInitialRelaxation();

   ColumnIndexType numColumns = 9;
   if ( !bIgnoreInitialRelaxation )
   {
      numColumns++; // fpR0
   }

   if ( pStrands->GetTemporaryStrandUsage() != pgsTypes::ttsPretensioned )
   {
      numColumns++; // fpp
   }

   GET_IFACE2(pBroker,IStrandGeometry,pStrandGeom);
   StrandIndexType NtMax = pStrandGeom->GetMaxStrands(segmentKey,pgsTypes::Temporary);
   if ( 0 == NtMax  )
   {
      numColumns--; // omit fptr
   }

   // Create and configure the table
   CTotalPrestressLossTable* table = new CTotalPrestressLossTable( numColumns, pDisplayUnits );
   rptStyleManager::ConfigureTable(table);

   std::_tstring strImagePath(rptStyleManager::GetImagePath());
   
   rptParagraph* pParagraph = new rptParagraph(rptStyleManager::GetHeadingStyle());
   *pChapter << pParagraph;
   pParagraph->SetName(_T("Total Prestress Loss"));
   *pParagraph << pParagraph->GetName() << rptNewLine;

   pParagraph = new rptParagraph;
   *pChapter << pParagraph;
   *pParagraph << _T("Prestress losses listed are not adjusted to account for the gradual buildup of the strand force over the transfer length (5.9.4.3.1)") << rptNewLine;

   // delta fpT is the total change in strand stress, including the elastic gains due to deck placement and superimposed dead loads.
   // It is the same as delta fpT in the Effective Prestress table.
   *pParagraph << symbol(DELTA) << RPT_STRESS(_T("pT")) << _T(" = ");
   if ( !bIgnoreInitialRelaxation )
   {
      *pParagraph << symbol(DELTA) << RPT_STRESS(_T("pR0")) << _T(" + ");
   }

   *pParagraph << symbol(DELTA) << RPT_STRESS(_T("pES")) << _T(" + ");

   if (pSegmentData->GetSegmentMaterial(segmentKey)->Concrete.Type == pgsTypes::PCI_UHPC)
   {
      *pParagraph << symbol(DELTA) << RPT_STRESS(_T("pAS")) << _T(" + ");
   }

   if ( 0 < NtMax && pStrands->GetTemporaryStrandUsage() != pgsTypes::ttsPretensioned )
   {
      *pParagraph << symbol(DELTA) << RPT_STRESS(_T("pp")) << _T(" + ");
   }

   if ( 0 < NtMax )
   {
      *pParagraph << symbol(DELTA) << RPT_STRESS(_T("ptr")) << _T(" + ");
   }

   *pParagraph << symbol(DELTA) << RPT_STRESS(_T("pLT"));
   *pParagraph << _T(" - ") << symbol(DELTA) << RPT_STRESS(_T("pED"));
   *pParagraph << _T(" - ") << symbol(DELTA) << RPT_STRESS(_T("pSIDL")) << rptNewLine;

   if ( bIgnoreInitialRelaxation )
   {
      *pParagraph << rptRcEquation(strImagePath + _T("LossEq_PercentLoss.png"), _T("\\begin{aligned} \\%\\text{ Loss Initial} &= \\dfrac{\\Delta f_{pES}}{f_{pj}} \\\\ \\%\\text{ Loss Final (Time dependent losses only)} &= \\dfrac{\\Delta f_{pLT}}{f_{pj}} \\\\ \\%\\text{ Loss Total (Time dependent losses and instantaneous effects)} &= \\dfrac{f_{pj} - f_{pe}}{f_{pj}} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
   }
   else
   {
      *pParagraph << rptRcEquation(strImagePath + _T("LossEq_PercentLoss_R0.png"), _T("\\begin{aligned} \\%\\text{ Loss Initial} &= \\dfrac{\\Delta f_{pR0} + \\Delta f_{pES}}{f_{pj}} \\\\ \\%\\text{ Loss Final (Time dependent losses only)} &= \\dfrac{\\Delta f_{pR0} + \\Delta f_{pLT}}{f_{pj}} \\\\ \\%\\text{ Loss Total (Time dependent losses and instantaneous effects)} &= \\dfrac{f_{pj} - f_{pe}}{f_{pj}} \\end{aligned}"), rptRcEquation::DisplayType::Block) << rptNewLine;
   }

   *pParagraph << table << rptNewLine;

   ColumnIndexType col = 0;
   (*table)(0,col++) << COLHDR(_T("Location from")<<rptNewLine<<_T("Left Support"),rptLengthUnitTag,  pDisplayUnits->GetSpanLengthUnit() );

   if ( !bIgnoreInitialRelaxation )
   {
      (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pR0")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   }

   (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pES")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0,col++) << _T("% Loss") << rptNewLine << _T("Initial");

   if ( 0 < NtMax && pStrands->GetTemporaryStrandUsage() != pgsTypes::ttsPretensioned ) 
   {
      (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pp")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   }

   if ( 0 < NtMax )
   {
      (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("ptr")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   }

   (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pLT")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0,col++) << _T("% Loss") << rptNewLine << _T("Final");
   (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pT")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0,col++) << COLHDR(RPT_STRESS(_T("pe")), rptStressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0,col++) << _T("% Loss") << rptNewLine << _T("Total");

   table->m_NtMax = NtMax;
   table->m_pStrands = pStrands;
   table->m_bIgnoreInitialRelaxation = bIgnoreInitialRelaxation;

   return table;
}

void CTotalPrestressLossTable::AddRow(rptChapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,RowIndexType row,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
   ColumnIndexType col = 1;
   RowIndexType rowOffset = GetNumberOfHeaderRows() - 1;

   Float64 dfpR0 = 0;
   if ( !m_bIgnoreInitialRelaxation )
   {
      dfpR0 = pDetails->pLosses->PermanentStrand_RelaxationLossesBeforeTransfer();
      (*this)(row+rowOffset,col++) << stress.SetValue(dfpR0);
   }

   Float64 dfpES = pDetails->pLosses->PermanentStrand_ElasticShorteningLosses();
   (*this)(row+rowOffset,col++) << stress.SetValue(dfpES);

   Float64 fpj = pDetails->pLosses->GetFpjPermanent();

   (*this)(row+rowOffset,col++) << scalar.SetValue( 100*(fpj - (fpj - (dfpR0+dfpES)))/fpj );
   
   Float64 dfpp = 0;
   if ( 0 < m_NtMax && m_pStrands->GetTemporaryStrandUsage() != pgsTypes::ttsPretensioned ) 
   {
      dfpp = pDetails->pLosses->GetDeltaFpp();
      (*this)(row+rowOffset,col++) << stress.SetValue(dfpp);
   }

   Float64 dfptr = 0;
   if ( 0 < m_NtMax )
   {
      dfptr = pDetails->pLosses->GetDeltaFptr();
      (*this)(row+rowOffset,col++) << stress.SetValue(dfptr);
   }


   Float64 dfpLT = pDetails->pLosses->TimeDependentLosses();
   (*this)(row+rowOffset,col++) << stress.SetValue(dfpLT);
   (*this)(row+rowOffset,col++) << scalar.SetValue( 100*(fpj - (fpj - (dfpR0+dfpLT)))/fpj );

   Float64 dfpT = pDetails->pLosses->PermanentStrand_Final(); 

   Float64 dfpED   = pDetails->pLosses->ElasticGainDueToDeckPlacement(true/*apply elastic gains reduction*/);
   Float64 dfpSIDL = pDetails->pLosses->ElasticGainDueToSIDL(true/*apply elastic gains reduction*/);

   dfpT += dfpES + dfpp + dfptr - dfpED - dfpSIDL;
   (*this)(row+rowOffset,col++) << stress.SetValue(dfpT);

   // NOTE: we could report fpe = fpj - dfpT but it wouldn't account for the prestress transfer adjustment
   // for that reason we report the actual effective prestress based on fpe = P/Aps 
   // where P accounts for the prestress transfer adjustment
   GET_IFACE2(pBroker,IIntervals,pIntervals);
   IntervalIndexType intervalIdx = pIntervals->GetIntervalCount()-1;

   GET_IFACE2(pBroker, IPretensionForce, pPrestressForce);
   Float64 fpe = pPrestressForce->GetEffectivePrestress(poi,pgsTypes::Permanent,intervalIdx,pgsTypes::End);

   (*this)(row+rowOffset,col++) << stress.SetValue(fpe);

   (*this)(row+rowOffset,col++) << scalar.SetValue( 100*(fpj-fpe)/fpj );
}
