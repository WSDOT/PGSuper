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

#include "stdafx.h"
#include "Beams.h"
#include "AutogenousShrinkageTable.h"
#include <IFace\Bridge.h>
#include <IFace\Intervals.h>
#include <IFace/PointOfInterest.h>

#include <LRFD\PCIUHPCLosses.h>

using namespace WBFL::Reporter;


CAutogenousShrinkageTable::CAutogenousShrinkageTable(ColumnIndexType NumColumns, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) :
Table(NumColumns,0)
{
   DEFINE_UV_PROTOTYPE( spanloc,     pDisplayUnits->GetSpanLengthUnit(),      false );
   DEFINE_UV_PROTOTYPE( gdrloc,      pDisplayUnits->GetSpanLengthUnit(),      false );
   DEFINE_UV_PROTOTYPE( mod_e,       pDisplayUnits->GetModEUnit(),            false );
   DEFINE_UV_PROTOTYPE( area,        pDisplayUnits->GetAreaUnit(),            false );
   DEFINE_UV_PROTOTYPE( mom_inertia, pDisplayUnits->GetMomentOfInertiaUnit(), false );
   DEFINE_UV_PROTOTYPE( ecc,         pDisplayUnits->GetComponentDimUnit(),    false );
   DEFINE_UV_PROTOTYPE( stress,      pDisplayUnits->GetStressUnit(),          false );
}

CAutogenousShrinkageTable* CAutogenousShrinkageTable::PrepareTable(Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,bool bTemporaryStrands,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
   std::_tstring strImagePath(StyleManager::GetImagePath());

   GET_IFACE2(pBroker,IIntervals,pIntervals);
   IntervalIndexType releaseIntervalIdx = pIntervals->GetPrestressReleaseInterval(segmentKey);

   GET_IFACE2(pBroker,IMaterials,pMaterials);
   Float64 Epp = pMaterials->GetStrandMaterial(segmentKey,pgsTypes::Straight)->GetE(); // OK to use Straight since we just want E
   Float64 Ept = pMaterials->GetStrandMaterial(segmentKey,pgsTypes::Temporary)->GetE();

   Paragraph* pParagraph = new Paragraph(StyleManager::GetHeadingStyle());
   *pChapter << pParagraph;
   pParagraph->SetName(_T("Autogenous Shrinkage"));
   *pParagraph << pParagraph->GetName() << rptNewLine;

   pParagraph = new Paragraph;
   *pChapter << pParagraph;

   *pParagraph << _T("PCI UHPC SDG E.9.2.2.2") << rptNewLine;

   GET_IFACE2(pBroker,ISectionProperties,pSectProp);
   pgsTypes::SectionPropertyMode spMode = pSectProp->GetSectionPropertiesMode();

   // create and configure the table
   GET_IFACE2(pBroker, IGirder, pGirder);
   bool bIsPrismatic = pGirder->IsPrismatic(releaseIntervalIdx, segmentKey);

   GET_IFACE2(pBroker, IBridge, pBridge);
   bool bIsAsymmetric = pBridge->HasAsymmetricGirders() || pBridge->HasAsymmetricPrestressing() ? true : false;

   ColumnIndexType numColumns = 3; // location, location, Aps_Perm

   // columns for section properties and total ps eccentricty
   if (bIsPrismatic)
   {
      if (bIsAsymmetric)
      {
         numColumns += 2; // epsx, epsy
      }
      else
      {
         numColumns += 1; // eps
      }
   }
   else
   {
      // for prismatic girders, properties are the same along the length of the girder so they are reported
      // above the table... for non-prismatic girders, section properties change at each location
      if (bIsAsymmetric)
      {
         numColumns += 6; // A, Ixx, Iyy, Ixy, epsx, epsy
      }
      else
      {
         numColumns += 3; // A, Ixx, eps
      }
   }

   // permanent strands
   if (bIsAsymmetric)
   {
      numColumns += 3; // epx, epy, dfpAS
   }
   else
   {
      numColumns += 2; // ep, dfpAS
   }
   
   if ( bTemporaryStrands )
   {
      numColumns++; // Aps_Temp
      if (bIsAsymmetric)
      {
         numColumns += 3; // etx, ety, dfpAS
      }
      else
      {
         numColumns += 2; // et, dfpAS
      }
   }
    
   CAutogenousShrinkageTable* table = new CAutogenousShrinkageTable( numColumns, pDisplayUnits );
   StyleManager::ConfigureTable(table);
   
   table->m_bTemporaryStrands = bTemporaryStrands;
   table->m_bIsPrismatic      = bIsPrismatic;
   table->m_bIsAsymmetric = bIsAsymmetric;

   if (bIsAsymmetric)
   {
      if (spMode == pgsTypes::spmGross)
      {
         *pParagraph << Equation(strImagePath + _T("Delta_fpAS_Gross_Asymmetric.png"), _T("\\begin{aligned} \\Delta f_{pAS}\\text{ (Permanent Strands)} &= \\dfrac{\\varepsilon_{AS}E_p}{1 + \\dfrac{E_p}{E_{ci}}\\dfrac{A_{ps}}{A_g}\\left(1 + A_g\\dfrac{\\left(e_{psy}I_{yy} + e_{psx}I_{xy}\\right)e_{py} + \\left(e_{psx}I_{xx} + e_{psy}I_{xy}\\right)e_{px}}{I_{xx}I_{yy} - I_{xy}^2}\\right)} \\\\ \\Delta f_{pAS}\\text{ (Temporary Strands)} &= \\dfrac{\\varepsilon_{AS}E_p}{1 + \\dfrac{E_p}{E_{ci}}\\dfrac{A_{ps}}{A_g}\\left(1 + A_g\\dfrac{\\left(e_{psy}I_{yy} + e_{psx}I_{xy}\\right)e_{ty} + \\left(e_{psx}I_{xx} + e_{psy}I_{xy}\\right)e_{tx}}{I_{xx}I_{yy} - I_{xy}^2}\\right)} \\end{aligned}"), Equation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         *pParagraph << Equation(strImagePath + _T("Delta_fpAS_Transformed_Asymmetric.png"), _T("\\begin{aligned} \\Delta f_{pAS}\\text{ (Permanent Strands)} &= \\dfrac{\\varepsilon_{AS}E_p}{1 + \\dfrac{E_p}{E_{ci}}\\dfrac{A_{ps}}{A_g}\\left(1 + A_g\\dfrac{\\left(e_{psyn}I_{yyn} + e_{psxn}I_{xyn}\\right)e_{pyn} + \\left(e_{psxn}I_{xxn} + e_{psyn}I_{xyn}\\right)e_{pxn}}{I_{xxn}I_{yyn} - I_{xyn}^2}\\right)} \\\\ \\Delta f_{pAS}\\text{ (Temporary Strands)} &= \\dfrac{\\varepsilon_{AS}E_p}{1 + \\dfrac{E_p}{E_{ci}}\\dfrac{A_{ps}}{A_g}\\left(1 + A_g\\dfrac{\\left(e_{psyn}I_{yyn} + e_{psxn}I_{xyn}\\right)e_{tyn} + \\left(e_{psxn}I_{xxn} + e_{psyn}I_{xyn}\\right)e_{txn}}{I_{xxn}I_{yyn} - I_{xyn}^2}\\right)} \\end{aligned}"), Equation::DisplayType::Block) << rptNewLine;
      }
   }
   else
   {
      if (spMode == pgsTypes::spmGross)
      {
         *pParagraph << Equation(strImagePath + _T("Delta_fpAS_Gross.png"), _T("\\begin{aligned} \\Delta f_{pAS}\\text{ (Permanent Strands)} &= \\dfrac{\\varepsilon_{AS}E_p}{1 + \\dfrac{E_p A_{ps}}{E_{ci}A_g}\\left(1 + \\dfrac{A_g e_{ps}e_p}{I_g}\\right)} \\\\ \\Delta f_{pAS}\\text{ (Temporary Strands)} &= \\dfrac{\\varepsilon_{AS}E_p}{1 + \\dfrac{E_p A_{ps}}{E_{ci}A_g}\\left(1 + \\dfrac{A_g e_{ps}e_t}{I_g}\\right)} \\end{aligned}"), Equation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         *pParagraph << Equation(strImagePath + _T("Delta_fpAS_Transformed.png"), _T("\\begin{aligned} \\Delta f_{pAS}\\text{ (Permanent Strands)} &= \\dfrac{\\varepsilon_{AS}E_p}{1 + \\dfrac{E_p A_{ps}}{E_{ci}A_{gt}}\\left(1 + \\dfrac{A_{gt}e_{pst}e_{pt}}{I_{gt}}\\right)} \\\\ \\Delta f_{pAS}\\text{ (Temporary Strands)} &= \\dfrac{\\varepsilon_{AS}E_p}{1 + \\dfrac{E_p A_{ps}}{E_{ci}A_{gt}}\\left(1 + \\dfrac{A_{gt}e_{pst}e_{tt}}{I_{gt}}\\right)} \\end{aligned}"), Equation::DisplayType::Block) << rptNewLine;
      }
   }
   
   *pParagraph << Sub2(symbol(epsilon), _T("AS")) << _T(" = ") << pMaterials->GetSegmentAutogenousShrinkage(segmentKey)*1e3 << _T("x") << Super2(_T("10"),_T("-3")) << rptNewLine;

   table->mod_e.ShowUnitTag(true);
   table->area.ShowUnitTag(true);
   table->mom_inertia.ShowUnitTag(true);
   table->stress.ShowUnitTag(true);
   if ( bIsPrismatic )
   {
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
            *pParagraph << Sub2(_T("A"), _T("g")) << _T(" = ") << table->area.SetValue(Ag) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("xx")) << _T(" = ") << table->mom_inertia.SetValue(Ixx) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("yy")) << _T(" = ") << table->mom_inertia.SetValue(Iyy) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("xy")) << _T(" = ") << table->mom_inertia.SetValue(Ixy) << rptNewLine;
         }
         else
         {
            *pParagraph << Sub2(_T("A"), _T("gt")) << _T(" = ") << table->area.SetValue(Ag) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("xxt")) << _T(" = ") << table->mom_inertia.SetValue(Ixx) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("yyt")) << _T(" = ") << table->mom_inertia.SetValue(Iyy) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("xyt")) << _T(" = ") << table->mom_inertia.SetValue(Ixy) << rptNewLine;
         }

      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            *pParagraph << Sub2(_T("A"), _T("g")) << _T(" = ") << table->area.SetValue(Ag) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("g")) << _T(" = ") << table->mom_inertia.SetValue(Ixx) << rptNewLine;
         }
         else
         {
            *pParagraph << Sub2(_T("A"), _T("gt")) << _T(" = ") << table->area.SetValue(Ag) << rptNewLine;
            *pParagraph << Sub2(_T("I"), _T("gt")) << _T(" = ") << table->mom_inertia.SetValue(Ixx) << rptNewLine;
         }
      }
   }

   if ( bTemporaryStrands )
   {
      *pParagraph << Sub2(_T("E"),_T("p")) << _T(" (Permanent) = ") << table->mod_e.SetValue(Epp) << rptNewLine;
      *pParagraph << Sub2(_T("E"),_T("p")) << _T(" (Temporary) = ") << table->mod_e.SetValue(Ept) << rptNewLine;
   }
   else
   {
      *pParagraph << Sub2(_T("E"),_T("p")) << _T(" = ") << table->mod_e.SetValue(Epp) << rptNewLine;
   }

   table->mod_e.ShowUnitTag(false);
   table->area.ShowUnitTag(false);
   table->mom_inertia.ShowUnitTag(false);
   table->stress.ShowUnitTag(false);
   
   *pParagraph << table << rptNewLine;
   
   ColumnIndexType col = 0;
   (*table)(0,col++) << COLHDR(_T("Location from")<<rptNewLine<<_T("End of Girder"),LengthUnitTag,  pDisplayUnits->GetSpanLengthUnit() );
   (*table)(0,col++) << COLHDR(_T("Location from")<<rptNewLine<<_T("Left Support"),LengthUnitTag,  pDisplayUnits->GetSpanLengthUnit() );
   
   if (bIsPrismatic)
   {
      if (bIsAsymmetric)
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psx")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psy")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psxt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psyt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("ps")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pst")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
   }
   else
   {
      if (bIsAsymmetric)
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("g")), AreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xx")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("yy")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xy")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psx")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psy")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("gt")), AreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xxt")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("yyt")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xyt")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psxt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("psyt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("g")), AreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("g")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("ps")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("A"), _T("gt")), AreaUnitTag, pDisplayUnits->GetAreaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("gt")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pst")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
   }
   
  
   if ( bTemporaryStrands )
   {
      // we have temporary strands so we need two header rows
      table->SetNumberOfHeaderRows(2);
   
      // all preceding columns need to span 2 rows
      for (ColumnIndexType c = 0; c < col; c++)
      {
         table->SetRowSpan(0, c, 2);
      }
   
      table->SetColumnSpan(0,col,bIsAsymmetric ? 4 : 3);
      (*table)(0,col) << _T("Permanent Strands");
   
      (*table)(1, col++) << COLHDR(Sub2(_T("A"),_T("p")), AreaUnitTag, pDisplayUnits->GetAreaUnit());
      if (bIsAsymmetric)
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("px")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("py")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("pxt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("pyt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("p")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("pt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
   
      (*table)(1,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pAS")), StressUnitTag, pDisplayUnits->GetStressUnit() );
   
      // temp
      table->SetColumnSpan(0, col, bIsAsymmetric ? 4 : 3);
      (*table)(0, col) << _T("Temporary Strands");
      (*table)(1, col++) << COLHDR(Sub2(_T("A"), _T("t")), AreaUnitTag, pDisplayUnits->GetAreaUnit());
      if (bIsAsymmetric)
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("tx")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("ty")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("txt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("tyt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("t")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(1, col++) << COLHDR(Sub2(_T("e"), _T("tt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
   
      (*table)(1,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pAS")), StressUnitTag, pDisplayUnits->GetStressUnit() );
   }
   else
   {
      (*table)(0, col++) << COLHDR(RPT_APS, AreaUnitTag, pDisplayUnits->GetAreaUnit());
      if (bIsAsymmetric)
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("px")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("py")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pxt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pyt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("p")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
         }
      }
   
   
      (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pAS")), StressUnitTag, pDisplayUnits->GetStressUnit() );
   }
   
   *pParagraph << rptNewLine;
   
   return table;
}

void CAutogenousShrinkageTable::AddRow(Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,RowIndexType row,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
   ColumnIndexType col = 2;
   RowIndexType rowOffset = GetNumberOfHeaderRows()-1;

   Float64 Ag, Ybg, Ixx, Iyy, Ixy;
   pDetails->pLosses->GetNoncompositeProperties(&Ag, &Ybg, &Ixx, &Iyy, &Ixy);

   if (m_bIsPrismatic)
   {
      if (m_bIsAsymmetric)
      {
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccpgRelease().X());
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccpgRelease().Y());
      }
      else
      {
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccpgRelease().Y());
      }
   }
   else
   {
      if (m_bIsAsymmetric)
      {
         (*this)(row + rowOffset, col++) << area.SetValue(Ag);
         (*this)(row + rowOffset, col++) << mom_inertia.SetValue(Ixx);
         (*this)(row + rowOffset, col++) << mom_inertia.SetValue(Iyy);
         (*this)(row + rowOffset, col++) << mom_inertia.SetValue(Ixy);
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccpgRelease().X());
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccpgRelease().Y());
      }
      else
      {
         (*this)(row + rowOffset, col++) << area.SetValue(Ag);
         (*this)(row + rowOffset, col++) << mom_inertia.SetValue(Ixx);
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccpgRelease().Y());
      }
   }

   const std::shared_ptr<const WBFL::LRFD::PCIUHPCLosses> pLosses = std::dynamic_pointer_cast<const WBFL::LRFD::PCIUHPCLosses>(pDetails->pLosses);
   ATLASSERT(pLosses.use_count() == pDetails->pLosses.use_count());

   (*this)(row + rowOffset, col++) << area.SetValue(pDetails->pLosses->GetApsPermanent());
   if (m_bIsAsymmetric)
   {
      (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentRelease().X());
   }
   (*this)(row+rowOffset,col++) << ecc.SetValue( pDetails->pLosses->GetEccPermanentRelease().Y() );
   (*this)(row+rowOffset,col++) << stress.SetValue( pLosses->PermanentStrand_AutogenousShrinkage() );

   if ( m_bTemporaryStrands )
   {
      (*this)(row + rowOffset, col++) << area.SetValue(pDetails->pLosses->GetApsTemporary());
      if (m_bIsAsymmetric)
      {
         (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccTemporary().X());
      }
      (*this)(row + rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccTemporary().Y());
      (*this)(row + rowOffset, col++) << stress.SetValue( pLosses->TemporaryStrand_AutogenousShrinkage() );
   }
}
