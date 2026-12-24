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

// ElasticGainDueToDeckPlacementTable.cpp : Implementation of CElasticGainDueToDeckPlacementTable
#include "stdafx.h"
#include "Beams.h"
#include "ElasticGainDueToDeckPlacementTable.h"
#include <IFace\Bridge.h>
#include <IFace\Project.h>
#include <IFace\Intervals.h>
#include <IFace\AnalysisResults.h>
#include <IFace/PointOfInterest.h>

#include <PsgLib\SpecLibraryEntry.h>

using namespace WBFL::Reporter;

CElasticGainDueToDeckPlacementTable::CElasticGainDueToDeckPlacementTable(ColumnIndexType NumColumns, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) :
Table(NumColumns,0)
{
   DEFINE_UV_PROTOTYPE( spanloc,     pDisplayUnits->GetSpanLengthUnit(),      false );
   DEFINE_UV_PROTOTYPE( gdrloc,      pDisplayUnits->GetSpanLengthUnit(),      false );
   DEFINE_UV_PROTOTYPE( cg,          pDisplayUnits->GetComponentDimUnit(),    false );
   DEFINE_UV_PROTOTYPE( mod_e,       pDisplayUnits->GetModEUnit(),            false );
   DEFINE_UV_PROTOTYPE( force,       pDisplayUnits->GetGeneralForceUnit(),    false );
   DEFINE_UV_PROTOTYPE( area,        pDisplayUnits->GetAreaUnit(),            false );
   DEFINE_UV_PROTOTYPE( mom_inertia, pDisplayUnits->GetMomentOfInertiaUnit(), false );
   DEFINE_UV_PROTOTYPE( ecc,         pDisplayUnits->GetComponentDimUnit(),    false );
   DEFINE_UV_PROTOTYPE( moment,      pDisplayUnits->GetMomentUnit(),          false );
   DEFINE_UV_PROTOTYPE( stress,      pDisplayUnits->GetStressUnit(),          false );
}

CElasticGainDueToDeckPlacementTable* CElasticGainDueToDeckPlacementTable::PrepareTable(Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
   // Create and configure the table
   GET_IFACE2(pBroker, IBridge, pBridge);
   pgsTypes::SupportedDeckType deckType = pBridge->GetDeckType();

   GET_IFACE2(pBroker, IProductLoads, pProductLoads);
   GET_IFACE2(pBroker,IUserDefinedLoads,pUDL);
   GET_IFACE2(pBroker, IGirder, pGirder);
   bool bHasUserLoads = pUDL->DoUserLoadsExist(segmentKey);
   bool bHasDeckPanel = (deckType == pgsTypes::sdtCompositeSIP ? true : false);
   bool bHasLongitudinalJoints = pProductLoads->HasLongitudinalJointLoad();
   bool bHasDeckLoads = pGirder->HasStructuralLongitudinalJoints() || deckType == pgsTypes::sdtNone ? false : true; // if longitudinal joints are structural the deck dead loads go on the composite section

   GET_IFACE2(pBroker,IIntervals,pIntervals);
   IntervalIndexType castDeckIntervalIdx = pIntervals->GetFirstCastDeckInterval();
   IntervalIndexType releaseIntervalIdx = pIntervals->GetPrestressReleaseInterval(segmentKey);

   bool bIsPrismatic = pGirder->IsPrismatic(releaseIntervalIdx, segmentKey);

   bool bIsAsymmetric = pBridge->HasAsymmetricGirders() || pBridge->HasAsymmetricPrestressing() ? true : false;

   ColumnIndexType numColumns = 5; // Location, Diaphragm, Madl, delta_f'cd, dfpED

   if (bHasDeckLoads)
   {
      numColumns += 2;
   }

   if (bHasUserLoads)
   {
      numColumns += 2;
   }

   if (bHasDeckPanel)
   {
      numColumns++;
   }

   if (bHasLongitudinalJoints)
   {
      numColumns++;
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
         numColumns += 5; // Ixx, Ixy, Ixy, epsx, epsy
      }
      else
      {
         numColumns += 2; // Ig, eps
      }
   }


   CElasticGainDueToDeckPlacementTable* table = new CElasticGainDueToDeckPlacementTable( numColumns, pDisplayUnits);
   StyleManager::ConfigureTable(table);

   table->m_bIsPrismatic = bIsPrismatic;
   table->m_bIsAsymmetric = bIsAsymmetric;
   table->m_bHasDeckLoads = bHasDeckLoads;
   table->m_bHasDeckPanel = bHasDeckPanel;
   table->m_bHasUserLoads = bHasUserLoads;
   table->m_bHasLongitudinalJoints = bHasLongitudinalJoints;
   table->scalar.SetFormat(WBFL::System::NumericFormatTool::Format::Fixed);
   table->scalar.SetWidth(5);
   table->scalar.SetPrecision(2);

   std::_tstring strImagePath(StyleManager::GetImagePath());

   GET_IFACE2(pBroker,IMaterials,pMaterials);
   Float64 Ec = pMaterials->GetSegmentEc(segmentKey,castDeckIntervalIdx);
   Float64 Ep = pMaterials->GetStrandMaterial(segmentKey,pgsTypes::Straight)->GetE(); // Ok to use straight since we just want E

   GET_IFACE2(pBroker,ISectionProperties,pSectProp);
   pgsTypes::SectionPropertyMode spMode = pSectProp->GetSectionPropertiesMode();

   Paragraph* pParagraph = new Paragraph(StyleManager::GetHeadingStyle());
   *pChapter << pParagraph;
   pParagraph->SetName(_T("Elastic Gain Due to Additional Dead Load"));
   *pParagraph << pParagraph->GetName() << rptNewLine;

   pParagraph = new Paragraph;
   *pChapter << pParagraph;

   *pParagraph << _T("Change in strand stress due to loads applied to the non-composite girder") << rptNewLine;
   *pParagraph << rptNewLine;
   if (bHasDeckLoads)
   {
      *pParagraph << Equation(strImagePath + _T("Madl1.png"), _T("M_{adl} = K_s M_{slab}"), Equation::DisplayType::InLine);
   }
   else
   {
      *pParagraph << Equation(strImagePath + _T("Madl2.png"), _T("M_{adl} = K_s M_{slab} + K_h M_{haunch} + K_d M_{diaphragm} + K_{dc}M_{\\text{User DC}} + K_{dw}M_{\\text{User DW}}"), Equation::DisplayType::InLine);
   }

   if (bHasDeckPanel)
   {
      *pParagraph << Equation(strImagePath + _T("Mpanel.png"), _T("+ K_s M_{panel}"), Equation::DisplayType::InLine);
   }

   if (bHasDeckLoads)
   {
      *pParagraph << Equation(strImagePath + _T("Mhaunch.png"), _T("+ K_h M_{haunch}"), Equation::DisplayType::InLine);
      *pParagraph << Equation(strImagePath + _T("Mdiaphragm.png"), _T("+ K_d M_{diaphragm}"), Equation::DisplayType::InLine);
   }

   if (bHasLongitudinalJoints)
   {
      *pParagraph << Equation(strImagePath + _T("Mlj.png"), _T("+ K_d M_{\\text{longitudinal joint}}"), Equation::DisplayType::InLine);
   }

   if (bHasUserLoads)
   {
      *pParagraph << Equation(strImagePath + _T("Muser.png"), _T("+ K_{dc}M_{\\text{User DC}} + K_{dw}M_{\\text{User DW}}"), Equation::DisplayType::InLine);
   }

   *pParagraph << rptNewLine;


   *pParagraph << Sub2(_T("M"),_T("Diaphragm")) << _T(" includes shear key dead load if applicable") << rptNewLine;

   if (bIsAsymmetric)
   {
      if (spMode == pgsTypes::spmGross)
      {
         *pParagraph << Equation(strImagePath + _T("DeltaFcd_Gross_Asymmetric.png"), _T("\\Delta f'_{cd} = \\dfrac{M_{adl}\\left(I_{yy}e_{py} + I_{xy}e_{px}\\right)}{I_{xx}I_{yy} - I_{xy}^2}"), Equation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         *pParagraph << Equation(strImagePath + _T("DeltaFcd_Transformed_Asymmetric.png"), _T("\\Delta f'_{cd} = \\dfrac{M_{adl}\\left(I_{yyt}e_{pyt} + I_{xyt}e_{pxt}\\right)}{I_{xxt}I_{yyt} - I_{xyt}^2}"), Equation::DisplayType::Block) << rptNewLine;
      }
   }
   else
   {
      if (spMode == pgsTypes::spmGross)
      {
         *pParagraph << Equation(strImagePath + _T("DeltaFcd_Gross.png"), _T("\\Delta f'_{cd} = \\dfrac{M_{adl}e_p}{I_g}"), Equation::DisplayType::Block) << rptNewLine;
      }
      else
      {
         *pParagraph << Equation(strImagePath + _T("DeltaFcd_Transformed.png"), _T("\\Delta f'_{cd} = \\dfrac{M_{adl}e_{pt}}{I_{gt}}"), Equation::DisplayType::Block) << rptNewLine;
      }
   }

   *pParagraph << Equation(strImagePath + _T("ElasticGain.png"), _T("\\Delta f_{pED} = \\dfrac{E_p}{E_c}\\Delta f'_{cd}"), Equation::DisplayType::Block) << rptNewLine;

   table->mod_e.ShowUnitTag(true);
   table->mom_inertia.ShowUnitTag(true);
   *pParagraph << Sub2(_T("E"),_T("p")) << _T(" = ") << table->mod_e.SetValue( Ep ) << rptNewLine;
   *pParagraph << Sub2(_T("E"),_T("c")) << _T(" = ") << table->mod_e.SetValue( Ec ) << rptNewLine;

   if (bIsPrismatic)
   {
      GET_IFACE2(pBroker, IPointOfInterest, pPoi);
      PoiList vPoi;
      pPoi->GetPointsOfInterest(segmentKey, POI_5L | POI_RELEASED_SEGMENT, &vPoi);
      ATLASSERT(vPoi.size() == 1);
      const pgsPointOfInterest& poi(vPoi.front());
      Float64 Ixx = pSectProp->GetIxx(releaseIntervalIdx, poi);
      if (bIsAsymmetric)
      {
         Float64 Iyy = pSectProp->GetIyy(releaseIntervalIdx, poi);
         Float64 Ixy = pSectProp->GetIxy(releaseIntervalIdx, poi);

         *pParagraph << Sub2(_T("I"), _T("xx")) << _T(" = ") << table->mom_inertia.SetValue(Ixx) << rptNewLine;
         *pParagraph << Sub2(_T("I"), _T("yy")) << _T(" = ") << table->mom_inertia.SetValue(Iyy) << rptNewLine;
         *pParagraph << Sub2(_T("I"), _T("xy")) << _T(" = ") << table->mom_inertia.SetValue(Ixy) << rptNewLine;
      }
      else
      {
         *pParagraph << Sub2(_T("I"), _T("g")) << _T(" = ") << table->mom_inertia.SetValue(Ixx) << rptNewLine;
      }
   }
   table->mod_e.ShowUnitTag(false);
   table->mom_inertia.ShowUnitTag(false);

   GET_IFACE2(pBroker,ISpecification,pSpec);
   GET_IFACE2(pBroker,ILibrary,pLibrary);
   const SpecLibraryEntry* pSpecEntry = pLibrary->GetSpecEntry(pSpec->GetSpecification().c_str());
   const auto& prestress_loss_criteria = pSpecEntry->GetPrestressLossCriteria();

   pgsTypes::AnalysisType analysisType = pSpec->GetAnalysisType();

   table->m_BAT = (analysisType == pgsTypes::Simple     ? pgsTypes::SimpleSpan : 
                   analysisType == pgsTypes::Continuous ? pgsTypes::ContinuousSpan : pgsTypes::MaxSimpleContinuousEnvelope);


   *pParagraph << rptNewLine;
   if (bHasDeckLoads)
   {
      if (bHasDeckPanel)
      {
         *pParagraph << _T("Slab+Panel: ") << Sub2(_T("K"), _T("s")) << _T(" = ") << table->scalar.SetValue(prestress_loss_criteria.SlabElasticGain) << rptNewLine;
      }
      else
      {
         *pParagraph << _T("Slab: ") << Sub2(_T("K"), _T("s")) << _T(" = ") << table->scalar.SetValue(prestress_loss_criteria.SlabElasticGain) << rptNewLine;
      }

      *pParagraph << _T("Haunch: ") << Sub2(_T("K"), _T("h")) << _T(" = ") << table->scalar.SetValue(prestress_loss_criteria.SlabPadElasticGain) << rptNewLine;
   }
   *pParagraph << _T("Diaphragms: ") << Sub2(_T("K"),_T("d")) << _T(" = ") << table->scalar.SetValue(prestress_loss_criteria.DiaphragmElasticGain) << rptNewLine;

   if ( bHasUserLoads )
   {
      *pParagraph << _T("User DC: ") << Sub2(_T("K"),_T("dc")) << _T(" = ") << table->scalar.SetValue(prestress_loss_criteria.UserDCElasticGain_BeforeDeckPlacement) << rptNewLine;
      *pParagraph << _T("User DW: ") << Sub2(_T("K"),_T("dw")) << _T(" = ") << table->scalar.SetValue(prestress_loss_criteria.UserDWElasticGain_BeforeDeckPlacement) << rptNewLine;
   }

   *pParagraph << table << rptNewLine;

   ColumnIndexType col = 0;
   (*table)(0,col++) << COLHDR(_T("Location from")<<rptNewLine<<_T("Left Support"),LengthUnitTag,  pDisplayUnits->GetSpanLengthUnit() );

   if (bHasDeckLoads)
   {
      (*table)(0, col++) << COLHDR(Sub2(_T("M"), pProductLoads->GetProductLoadName(pgsTypes::pftSlab)), MomentUnitTag, pDisplayUnits->GetMomentUnit());
   }
   
   if ( bHasDeckPanel )
   {
      (*table)(0,col++) << COLHDR(Sub2(_T("M"), pProductLoads->GetProductLoadName(pgsTypes::pftSlabPanel)), MomentUnitTag, pDisplayUnits->GetMomentUnit() );
   }

   if (bHasDeckLoads)
   {
      (*table)(0, col++) << COLHDR(Sub2(_T("M"), pProductLoads->GetProductLoadName(pgsTypes::pftSlabPad)), MomentUnitTag, pDisplayUnits->GetMomentUnit());
   }

   (*table)(0,col++) << COLHDR(Sub2(_T("M"), pProductLoads->GetProductLoadName(pgsTypes::pftDiaphragm)), MomentUnitTag, pDisplayUnits->GetMomentUnit() );

   if (bHasLongitudinalJoints)
   {
      (*table)(0, col++) << COLHDR(Sub2(_T("M"), pProductLoads->GetProductLoadName(pgsTypes::pftLongitudinalJoint)), MomentUnitTag, pDisplayUnits->GetMomentUnit());
   }
   
   if ( bHasUserLoads )
   {
      (*table)(0,col++) << COLHDR(Sub2(_T("M"), pProductLoads->GetProductLoadName(pgsTypes::pftUserDC)), MomentUnitTag, pDisplayUnits->GetMomentUnit() );
      (*table)(0,col++) << COLHDR(Sub2(_T("M"), pProductLoads->GetProductLoadName(pgsTypes::pftUserDW)), MomentUnitTag, pDisplayUnits->GetMomentUnit() );
   }
   
   (*table)(0,col++) << COLHDR(Sub2(_T("M"),_T("adl")), MomentUnitTag, pDisplayUnits->GetMomentUnit() );
   
   if (bIsPrismatic)
   {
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
   }
   else
   {
      if (bIsAsymmetric)
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("px")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("py")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xx")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("yy")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xy")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pxt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pyt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xxt")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("yyt")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("xyt")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
         }
      }
      else
      {
         if (spMode == pgsTypes::spmGross)
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("p")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("g")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
         }
         else
         {
            (*table)(0, col++) << COLHDR(Sub2(_T("e"), _T("pt")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
            (*table)(0, col++) << COLHDR(Sub2(_T("I"), _T("gt")), Length4UnitTag, pDisplayUnits->GetMomentOfInertiaUnit());
         }
      }
   }
   
   (*table)(0,col++) << COLHDR(symbol(DELTA) << italic(ON) << Sub2(_T("f'"),_T("cd")) << italic(OFF), StressUnitTag, pDisplayUnits->GetStressUnit() );
   (*table)(0,col++) << COLHDR(symbol(DELTA) << RPT_STRESS(_T("pED")), StressUnitTag, pDisplayUnits->GetStressUnit() );
   
   return table;
}

void CElasticGainDueToDeckPlacementTable::AddRow(Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,RowIndexType row,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level)
{
   const CSegmentKey& segmentKey(poi.GetSegmentKey());

   IndexType deckCastingRegionIdx = INVALID_INDEX;
   if (m_bHasDeckLoads)
   {
      GET_IFACE2(pBroker, IPointOfInterest, pPoi);
      deckCastingRegionIdx = pPoi->GetDeckCastingRegion(poi);
      ATLASSERT(deckCastingRegionIdx != INVALID_INDEX);
   }

   GET_IFACE2(pBroker,IIntervals,pIntervals);
   IntervalIndexType castDiaphragmIntervalIdx = pIntervals->GetCastIntermediateDiaphragmsInterval();
   IntervalIndexType castShearKeyIntervalIdx = pIntervals->GetCastShearKeyInterval();
   IntervalIndexType castDeckIntervalIdx = pIntervals->GetCastDeckInterval(deckCastingRegionIdx);
   IntervalIndexType castLongitudinalJointIntervalIdx = pIntervals->GetCastLongitudinalJointInterval();
   IntervalIndexType noncompositeUserLoadIntervalIdx = pIntervals->GetNoncompositeUserLoadInterval();

   GET_IFACE2(pBroker,IProductForces,pProdForces);
   ColumnIndexType col = 1;
   RowIndexType rowOffset = GetNumberOfHeaderRows() - 1;

   if (m_bHasDeckLoads)
   {
      (*this)(row+rowOffset, col++) << moment.SetValue(pProdForces->GetMoment(castDeckIntervalIdx, pgsTypes::pftSlab, poi, m_BAT, rtIncremental));
   
      if ( m_bHasDeckPanel )
      {
         (*this)(row+rowOffset,col++) << moment.SetValue( pProdForces->GetMoment( castDeckIntervalIdx, pgsTypes::pftSlabPanel,      poi, m_BAT, rtIncremental ) );
      }
   
      (*this)(row+rowOffset, col++) << moment.SetValue(pProdForces->GetMoment(castDeckIntervalIdx, pgsTypes::pftSlabPad, poi, m_BAT, rtIncremental));
   }

   Float64 M = pProdForces->GetMoment(castDiaphragmIntervalIdx, pgsTypes::pftDiaphragm, poi, m_BAT, rtIncremental);
   if (castShearKeyIntervalIdx != INVALID_INDEX)
   {
      M += pProdForces->GetMoment(castShearKeyIntervalIdx, pgsTypes::pftShearKey, poi, m_BAT, rtIncremental);
   }
   (*this)(row+rowOffset,col++) << moment.SetValue( M );

   if (m_bHasLongitudinalJoints)
   {
      (*this)(row+rowOffset, col++) << moment.SetValue(pProdForces->GetMoment(castLongitudinalJointIntervalIdx, pgsTypes::pftLongitudinalJoint, poi, m_BAT, rtIncremental));
   }
   
   if ( m_bHasUserLoads )
   {
      (*this)(row+rowOffset,col++) << moment.SetValue( pProdForces->GetMoment(noncompositeUserLoadIntervalIdx, pgsTypes::pftUserDC, poi, m_BAT, rtIncremental ) );
      (*this)(row+rowOffset,col++) << moment.SetValue( pProdForces->GetMoment(noncompositeUserLoadIntervalIdx, pgsTypes::pftUserDW, poi, m_BAT, rtIncremental ) );
   }

   (*this)(row+rowOffset, col++) << moment.SetValue(pDetails->pLosses->GetAddlGdrMoment());

   Float64 Ag, Ybg, Ixx, Iyy, Ixy;
   pDetails->pLosses->GetNoncompositeProperties(&Ag, &Ybg, &Ixx, &Iyy, &Ixy);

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
      if (m_bIsAsymmetric)
      {
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().X());
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().Y());
         (*this)(row+rowOffset, col++) << mom_inertia.SetValue(Ixx);
         (*this)(row+rowOffset, col++) << mom_inertia.SetValue(Iyy);
         (*this)(row+rowOffset, col++) << mom_inertia.SetValue(Ixy);
      }
      else
      {
         (*this)(row+rowOffset, col++) << ecc.SetValue(pDetails->pLosses->GetEccPermanentFinal().Y());
         (*this)(row+rowOffset, col++) << mom_inertia.SetValue(Ixx);
      }
   }

   (*this)(row+rowOffset,col++) << stress.SetValue( pDetails->pLosses->GetDeltaFcd1(true/*apply elastic gains reduction*/) );
   (*this)(row+rowOffset,col++) << stress.SetValue( pDetails->pLosses->ElasticGainDueToDeckPlacement(true/*apply elastic gains reduction*/) );
}
