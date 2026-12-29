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

// TemporaryStrandRemovalTable.cpp : Implementation of CTemporaryStrandRemovalTable
#include "stdafx.h"
#include "Beams.h"
#include "TemporaryStrandRemovalTable.h"
#include <IFace\Bridge.h>
#include <IFace\Project.h>
#include <IFace\Intervals.h>
#include <IFace/PointOfInterest.h>

#include <PsgLib\SpecLibraryEntry.h>
#include <PsgLib\StrandData.h>

using namespace WBFL::Reporter;


CTemporaryStrandRemovalTable::CTemporaryStrandRemovalTable(ColumnIndexType NumColumns, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) :
Table(NumColumns,0)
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
}

CTemporaryStrandRemovalTable* CTemporaryStrandRemovalTable::PrepareTable(Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
   GET_IFACE2(pBroker,IIntervals,pIntervals);
   IntervalIndexType tsInstallIntervalIdx = pIntervals->GetTemporaryStrandInstallationInterval(segmentKey);
   IntervalIndexType tsRemovalIntervalIdx = pIntervals->GetTemporaryStrandRemovalInterval(segmentKey);

   GET_IFACE2(pBroker,IMaterials,pMaterials);
   Float64 Ec  = pMaterials->GetSegmentEc(segmentKey,tsRemovalIntervalIdx);
   Float64 Ep  = pMaterials->GetStrandMaterial(segmentKey,pgsTypes::Temporary)->GetE();

   GET_IFACE2(pBroker,IPointOfInterest, pPoi);
   PoiList vPoi;
   pPoi->GetPointsOfInterest(segmentKey, POI_5L | POI_RELEASED_SEGMENT, &vPoi);
   ATLASSERT(vPoi.size() == 1);
   const pgsPointOfInterest& poiMiddle(vPoi.front());

   GET_IFACE2(pBroker,IStrandGeometry,pStrandGeom);
   Float64 Apt = pStrandGeom->GetStrandArea(poiMiddle,tsInstallIntervalIdx,pgsTypes::Temporary);

   GET_IFACE2(pBroker,ISegmentData,pSegmentData);
   const CStrandData* pStrands = pSegmentData->GetStrandData(segmentKey);

   std::_tstring strImagePath(StyleManager::GetImagePath());

   ///////////////////////////////////////////////////////////////////////////////////////
   // Change in stress due to removal of temporary strands
   Paragraph* pParagraph = new Paragraph(StyleManager::GetHeadingStyle());
   *pChapter << pParagraph;
   pParagraph->SetName(_T("Effect of temporary strand removal on permanent strands"));
   *pParagraph << pParagraph->GetName() << rptNewLine;

   pParagraph = new Paragraph;
   *pChapter << pParagraph;

   GET_IFACE2(pBroker, ISectionProperties, pSectProp);
   pgsTypes::SectionPropertyMode spMode = pSectProp->GetSectionPropertiesMode();

   IntervalIndexType releaseIntervalIdx = pIntervals->GetPrestressReleaseInterval(segmentKey);

   GET_IFACE2(pBroker, IGirder, pGirder);
   bool bIsPrismatic = pGirder->IsPrismatic(releaseIntervalIdx, segmentKey);

   GET_IFACE2(pBroker, IBridge, pBridge);
   bool bIsAsymmetric = pBridge->HasAsymmetricGirders() || pBridge->HasAsymmetricPrestressing() ? true : false;

   // Create and configure the table
   ColumnIndexType numColumns = 6; // location, fpj, dfpH, Ptr, fptr, dfptr
   if (bIsPrismatic)
   {
      if (bIsAsymmetric)
      {
         numColumns += 4; // etx, ety, epx, epy
      }
      else
      {
         numColumns += 2; // et, ep
      }
   }
   else
   {
      if (bIsAsymmetric)
      {
         numColumns += 8; // Ag, Ixx, Iyy, Ixy, etx, ety, epx, epy
      }
      else
      {
         numColumns += 4; // Ag, Ig, et, ep
      }
   }

   CTemporaryStrandRemovalTable* table = new CTemporaryStrandRemovalTable( numColumns, pDisplayUnits );
   StyleManager::ConfigureTable(table);

   table->m_bIsPrismatic = bIsPrismatic;
   table->m_bIsAsymmetric = bIsAsymmetric;


   if ( pStrands->GetTemporaryStrandUsage() != pgsTypes::ttsPretensioned )
   {
      *pParagraph << Equation(strImagePath + _T("LossEq_Ptr_PT.png"), _T("P_{tr} = A_{t}\\left(f_{pj} - \\Delta f_{pF} - \\Delta f_{pA} - \\Delta f_{pt\\,avg} - \\Delta f_{pH}\\right)"), Equation::DisplayType::Block) << rptNewLine;
   }
   else
   {
      *pParagraph << Equation(strImagePath + _T("LossEq_Ptr.png"), _T("P_{tr} = A_{t}\\left(f_{pj} - \\Delta f_{pH}\\right)"), Equation::DisplayType::Block) << rptNewLine;
   }

   if (spMode == pgsTypes::spmGross)
   {
      if (bIsAsymmetric)
      {
         *pParagraph << Equation(strImagePath + _T("Delta_Fptr_Gross_Asymmetric.png"), _T("\\begin{aligned} f_{ptr} &= -\\dfrac{P_{tr}}{A_g} - \\dfrac{P_{tr}\\left(e_{tx}I_{xx} + e_{ty}I_{xy}\\right)}{I_{xx}I_{yy} - I_{xy}^2}e_{px} - \\dfrac{P_{tr}\\left(e_{ty}I_{yy} + e_{tx}I_{xy}\\right)}{I_{xx}I_{yy} - I_{xy}^2}e_{py} \\\\ \\Delta f_{ptr} &= -\\dfrac{E_p}{E_c}f_{ptr} \\end{aligned}"), Equation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         *pParagraph << Equation(strImagePath + _T("Delta_Fptr_Gross.png"), _T("\\begin{aligned} f_{ptr} &= -\\dfrac{P_{tr}}{A_g} - \\dfrac{P_{tr}e_t e_p}{I_g} \\\\ \\Delta f_{ptr} &= -\\dfrac{E_p}{E_c}f_{ptr} \\end{aligned}"), Equation::DisplayType::Block) << rptNewLine;
      }
   }
   else
   {
      if (bIsAsymmetric)
      {
         *pParagraph << Equation(strImagePath + _T("Delta_Fptr_Transformed_Asymmetric.png"), _T("\\begin{aligned} f_{ptr} &= -\\dfrac{P_{tr}}{A_g} - \\dfrac{P_{tr}\\left(e_{txt}I_{xxt} + e_{tyt}I_{xyt}\\right)}{I_{xxt}I_{yyt} - I_{xyt}^2}e_{pxt} - \\dfrac{P_{tr}\\left(e_{tyt}I_{yyt} + e_{txt}I_{xyt}\\right)}{I_{xxt}I_{yyt} - I_{xyt}^2}e_{pyt} \\\\ \\Delta f_{ptr} &= -\\dfrac{E_p}{E_c}f_{ptr} \\end{aligned}"), Equation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         *pParagraph << Equation(strImagePath + _T("Delta_Fptr_Transformed.png"), _T("\\begin{aligned} f_{ptr} &= -\\dfrac{P_{tr}}{A_{gt}} - \\dfrac{P_{tr}e_{tt}e_{pt}}{I_{gt}} \\\\ \\Delta f_{ptr} &= -\\dfrac{E_p}{E_c}f_{ptr} \\end{aligned}"), Equation::DisplayType::Block) << rptNewLine;
      }
   }

   table->mod_e.ShowUnitTag(true);
   table->ecc.ShowUnitTag(true);
   table->area.ShowUnitTag(true);
   table->mom_inertia.ShowUnitTag(true);

   if (bIsPrismatic)
   {
      GET_IFACE2(pBroker, IPointOfInterest, pPoi);
      PoiList vPoi;
      pPoi->GetPointsOfInterest(segmentKey, POI_5L | POI_RELEASED_SEGMENT, &vPoi);
      ATLASSERT(vPoi.size() == 1);
      const pgsPointOfInterest& poi(vPoi.front());
      Float64 Ag = pSectProp->GetAg(releaseIntervalIdx, poi);
      Float64 Ixx = pSectProp->GetIxx(releaseIntervalIdx, poi);
      Float64 Iyy = pSectProp->GetIyy(releaseIntervalIdx, poi);
      Float64 Ixy = pSectProp->GetIxy(releaseIntervalIdx, poi);
      if (spMode == pgsTypes::spmGross)
      {
         if (bIsAsymmetric)
         {
            *pParagraph << Sub2(_T("A"), _T("g")) << _T(" = ") << table->area.SetValue(Ag) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("xx")) << _T(" = ") << table->mom_inertia.SetValue(Ixx) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("yy")) << _T(" = ") << table->mom_inertia.SetValue(Iyy) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("xy")) << _T(" = ") << table->mom_inertia.SetValue(Ixy) << rptNewLine;
         }
         else
         {
            *pParagraph << Sub2(_T("A"), _T("g")) << _T(" = ") << table->area.SetValue(Ag) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("g")) << _T(" = ") << table->mom_inertia.SetValue(Ixx) << rptNewLine;
         }
      }
      else
      {
         if (bIsAsymmetric)
         {
            *pParagraph << Sub2(_T("A"), _T("gn")) << _T(" = ") << table->area.SetValue(Ag) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("xxn")) << _T(" = ") << table->mom_inertia.SetValue(Ixx) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("yyn")) << _T(" = ") << table->mom_inertia.SetValue(Iyy) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("xyn")) << _T(" = ") << table->mom_inertia.SetValue(Ixy) << rptNewLine;
         }
         else
         {
            *pParagraph << Sub2(_T("A"), _T("gn")) << _T(" = ") << table->area.SetValue(Ag) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("gn")) << _T(" = ") << table->mom_inertia.SetValue(Ixx) << rptNewLine;
         }
      }
   }

   *pParagraph << Sub2(_T("E"),_T("p")) << _T(" = ") << table->mod_e.SetValue(Ep) << rptNewLine;
   *pParagraph << Sub2(_T("E"),_T("c")) << _T(" = ") << table->mod_e.SetValue(Ec) << rptNewLine;
   *pParagraph << Sub2(_T("A"),_T("t")) << _T(" = ") << table->area.SetValue(Apt) << rptNewLine;


   table->mod_e.ShowUnitTag(false);
   table->ecc.ShowUnitTag(false);
   table->area.ShowUnitTag(false);
   table->mom_inertia.ShowUnitTag(false);

   *pParagraph << table << rptNewLine;

   ColumnIndexType col = 0;
   (*table)(0,col++) << COLHDR(_T("Location from")<<rptNewLine<<_T("Left Support"),LengthUnitTag,  pDisplayUnits->GetSpanLengthUnit() );
   (*table)(0,col++) << COLHDR(RPT_STRESS(_T("pj")), StressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pH")), StressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0,col++) << COLHDR(Sub2(_T("P"),_T("tr")),ForceUnitTag,pDisplayUnits->GetGeneralForceUnit());

   if (bIsPrismatic)
   {
      if (spMode == pgsTypes::spmGross)
      {
         if (bIsAsymmetric)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("tx")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("ty")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("px")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("py")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("t")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("p")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
      else
      {
         if (bIsAsymmetric)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("txt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("tyt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pxt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pyt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("tt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
   }
   else
   {
      if (spMode == pgsTypes::spmGross)
      {
         if (bIsAsymmetric)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("g")), AreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xx")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("yy")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xy")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("tx")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("ty")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("px")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("py")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("g")), AreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("g")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("t")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("p")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
      else
      {
         if (bIsAsymmetric)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("gt")), AreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xxt")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("yyt")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xyt")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("txt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("tyt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pxt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pyt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("gt")), AreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("gt")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("tt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
   }

   (*table)(0,col++) << COLHDR(RPT_STRESS(_T("ptr")), StressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("ptr")), StressUnitTag, pDisplayUnits->GetStressUnit() );

   return table;
}

void CTemporaryStrandRemovalTable::AddRow(Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,RowIndexType row,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
//   (*this)(row,0) << spanloc.SetValue(poi,end_size);
   ColumnIndexType col = 1;
   RowIndexType rowOffset = GetNumberOfHeaderRows() - 1;

   (*this)(row+rowOffset,col++) << stress.SetValue(pDetails->pLosses->GetFpjTemporary());
   (*this)(row+rowOffset,col++) << stress.SetValue(pDetails->pLosses->TemporaryStrand_AtShipping());
   (*this)(row+rowOffset,col++) << force.SetValue(pDetails->pLosses->GetPtr());

   if (m_bIsPrismatic)
   {
      if (m_bIsAsymmetric)
      {
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccTemporary().X());
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccTemporary().Y());
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().X());
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().Y());
      }
      else
      {
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccTemporary().Y());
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
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccTemporary().X());
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccTemporary().Y());
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().X());
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().Y());
      }
      else
      {
         (*this)(row+rowOffset, col++) << area.SetValue(Ag);
         (*this)(row+rowOffset, col++) << mom_inertia.SetValue(Ixx);
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccTemporary().Y());
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().Y());
      }
   }

   (*this)(row+rowOffset,col++) << stress.SetValue( pDetails->pLosses->GetFptr() );
   (*this)(row+rowOffset,col++) << stress.SetValue( pDetails->pLosses->GetDeltaFptr() );
}
