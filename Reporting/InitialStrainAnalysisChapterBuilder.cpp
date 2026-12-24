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
#include <Reporting\InitialStrainAnalysisChapterBuilder.h>
#include <Reporting\InitialStrainAnalysisReportSpecification.h>

#include <IFace/Tools.h>
#include <EAF/EAFDisplayUnits.h>
#include <IFace\PointOfInterest.h>
#include <IFace\Project.h>
#include <IFace\Bridge.h>
#include <IFace\PrestressForce.h>
#include <IFace\Intervals.h>

using namespace WBFL::Reporter;


CInitialStrainAnalysisChapterBuilder::CInitialStrainAnalysisChapterBuilder(bool bSelect) :
CPGSuperChapterBuilder(bSelect)
{
}

LPCTSTR CInitialStrainAnalysisChapterBuilder::GetName() const
{
   return TEXT("Initial Strain Analysis");
}

Chapter* CInitialStrainAnalysisChapterBuilder::Build(const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec,Uint16 level) const
{
   auto pGdrRptSpec = std::dynamic_pointer_cast<const CInitialStrainAnalysisReportSpecification>(pRptSpec);
   auto pBroker = pGdrRptSpec->GetBroker();

   const CGirderKey& girderKey(pGdrRptSpec->GetGirderKey());
   IntervalIndexType intervalIdx = pGdrRptSpec->GetInterval();

   Chapter* pChapter = CPGSuperChapterBuilder::Build(pRptSpec,level);
   Paragraph* pPara = new Paragraph;
   *pChapter << pPara;
   *pPara << _T("Interval ") << LABEL_INTERVAL(intervalIdx) << rptNewLine;

   GET_IFACE2(pBroker,IPointOfInterest,pPoi);
   PoiList vPoi;
   pPoi->GetPointsOfInterest(CSegmentKey(girderKey, ALL_SEGMENTS), &vPoi);

   GET_IFACE2(pBroker,ILosses,pLosses);

   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);
   INIT_UV_PROTOTYPE(ForceUnitValue,     force,      pDisplayUnits->GetGeneralForceUnit(),    false);
   INIT_UV_PROTOTYPE(MomentUnitValue,    moment,     pDisplayUnits->GetSmallMomentUnit(),     false);
   INIT_UV_PROTOTYPE(LengthUnitValue,    dist,       pDisplayUnits->GetSpanLengthUnit(),      false);

   for ( int i = 0; i < 3; i++ )
   {
      CString strLabel;
      strLabel.Format(_T("%s - Initial Strian Analysis"),i == 0 ? _T("Creep") : i == 1 ? _T("Shrinkage") : _T("Relaxation"));
      Table* pTable = StyleManager::CreateDefaultTable(12,strLabel);
      *pPara << pTable << rptNewLine;

      ColumnIndexType colIdx = 0;
      (*pTable)(0,colIdx++) << _T("ID");
      (*pTable)(0,colIdx++) << COLHDR(Sub2(_T("X"),_T("g")),LengthUnitTag,pDisplayUnits->GetSpanLengthUnit());
      (*pTable)(0,colIdx++) << COLHDR(Sub2(_T("P"),_T("r")),ForceUnitTag,pDisplayUnits->GetGeneralForceUnit());
      (*pTable)(0,colIdx++) << COLHDR(Sub2(_T("M"),_T("r")),MomentUnitTag,pDisplayUnits->GetSmallMomentUnit());
      (*pTable)(0,colIdx++) << COLHDR(Sub2(_T("F"),_T("x")),ForceUnitTag,pDisplayUnits->GetGeneralForceUnit());
      (*pTable)(0,colIdx++) << COLHDR(Sub2(_T("F"),_T("y")),ForceUnitTag,pDisplayUnits->GetGeneralForceUnit());
      (*pTable)(0,colIdx++) << COLHDR(Sub2(_T("M"),_T("z")),MomentUnitTag,pDisplayUnits->GetSmallMomentUnit());
      (*pTable)(0,colIdx++) << COLHDR(Sub2(_T("F"),_T("x")),ForceUnitTag,pDisplayUnits->GetGeneralForceUnit());
      (*pTable)(0,colIdx++) << COLHDR(Sub2(_T("F"),_T("y")),ForceUnitTag,pDisplayUnits->GetGeneralForceUnit());
      (*pTable)(0,colIdx++) << COLHDR(Sub2(_T("M"),_T("z")),MomentUnitTag,pDisplayUnits->GetSmallMomentUnit());
      (*pTable)(0,colIdx++) << COLHDR(Sub2(_T("P"),_T("re")),ForceUnitTag,pDisplayUnits->GetGeneralForceUnit());
      (*pTable)(0,colIdx++) << COLHDR(Sub2(_T("M"),_T("re")),MomentUnitTag,pDisplayUnits->GetSmallMomentUnit());

      RowIndexType rowIdx = pTable->GetNumberOfHeaderRows();
      for (const pgsPointOfInterest& poi : vPoi)
      {
         colIdx = 0;
         (*pTable)(rowIdx,colIdx++) << poi.GetID();

         Float64 Xg = pPoi->ConvertPoiToGirderCoordinate(poi);
         (*pTable)(rowIdx,colIdx++) << dist.SetValue(Xg);

         const LOSSDETAILS* pDetails = pLosses->GetLossDetails(poi,intervalIdx);
         const TIME_STEP_DETAILS& tsDetails(pDetails->TimeStepDetails[intervalIdx]);

         (*pTable)(rowIdx,colIdx++) << force.SetValue(tsDetails.Pr[i]);
         (*pTable)(rowIdx,colIdx++) << moment.SetValue(tsDetails.Mr[i]);

         //(*pTable)(rowIdx,colIdx++) << force.SetValue(tsDetails.Fx[i][pgsTypes::Back]);
         //(*pTable)(rowIdx,colIdx++) << force.SetValue(tsDetails.Fy[i][pgsTypes::Back]);
         //(*pTable)(rowIdx,colIdx++) << moment.SetValue(tsDetails.Mz[i][pgsTypes::Back]);

         //(*pTable)(rowIdx,colIdx++) << force.SetValue(tsDetails.Fx[i][pgsTypes::Ahead]);
         //(*pTable)(rowIdx,colIdx++) << force.SetValue(tsDetails.Fy[i][pgsTypes::Ahead]);
         //(*pTable)(rowIdx,colIdx++) << moment.SetValue(tsDetails.Mz[i][pgsTypes::Ahead]);

         //(*pTable)(rowIdx,colIdx++) << force.SetValue(tsDetails.Pre[i]);
         //(*pTable)(rowIdx,colIdx++) << moment.SetValue(tsDetails.Mre[i]);

         rowIdx++;
      } // next POI
   } // next i

   return pChapter;
}
