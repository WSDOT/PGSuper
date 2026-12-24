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
#include <Reporting\DuctGeometryCheckTable.h>

#include <PgsExt\GirderArtifact.h>
#include <PgsExt\DuctSizeArtifact.h>

#include <IFace/Tools.h>
#include <EAF/EAFDisplayUnits.h>
#include <IFace\Bridge.h>
#include <IFace/Limits.h>

using namespace WBFL::Reporter;



/****************************************************************************
CLASS
   CDuctGeometryCheckTable
****************************************************************************/

CDuctGeometryCheckTable::CDuctGeometryCheckTable()
{
}

CDuctGeometryCheckTable::CDuctGeometryCheckTable(const CDuctGeometryCheckTable& rOther)
{
   MakeCopy(rOther);
}

CDuctGeometryCheckTable::~CDuctGeometryCheckTable()
{
}

CDuctGeometryCheckTable& CDuctGeometryCheckTable::operator= (const CDuctGeometryCheckTable& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

//======================== OPERATIONS =======================================
void CDuctGeometryCheckTable::Build(Chapter* pChapter, std::shared_ptr<WBFL::EAF::Broker> pBroker, const pgsGirderArtifact* pGirderArtifact, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const
{
   const CGirderKey& girderKey = pGirderArtifact->GetGirderKey();

   GET_IFACE2(pBroker, ISegmentTendonGeometry, pSegmentTendonGeometry);
   DuctIndexType nMaxSegmentDucts = pSegmentTendonGeometry->GetMaxDuctCount(girderKey);

   GET_IFACE2(pBroker, IGirderTendonGeometry, pGirderTendonGeometry);
   DuctIndexType nGirderDucts = pGirderTendonGeometry->GetDuctCount(girderKey);

   if (nMaxSegmentDucts + nGirderDucts == 0)
   {
      // no ducts
      return;
   }

   GET_IFACE2(pBroker, IBridge, pBridge);
   SegmentIndexType nSegments = pBridge->GetSegmentCount(girderKey);

   INIT_UV_PROTOTYPE(LengthUnitValue, size, pDisplayUnits->GetSpanLengthUnit(), true);
   INIT_UV_PROTOTYPE(LengthUnitValue, radius, pDisplayUnits->GetSpanLengthUnit(), false);

   Paragraph* pPara = new Paragraph(StyleManager::GetHeadingStyle());
   *pPara << _T("Duct Geometry [5.4.6.1]");
   pPara->SetName(_T("Duct Geometry"));
   *pChapter << pPara;

   pPara = new Paragraph;
   *pChapter << pPara;

   if (WBFL::LRFD::BDSManager::Edition::EighthEdition2017 <= WBFL::LRFD::BDSManager::GetEdition())
   {
      (*pPara) << _T("Starting with LRFD 8th Edition 2017 the requirement for minimum radius of curvature of tendon ducts change from 30 ft for plastic and 20 ft for metal to ");
      (*pPara) << _T("\"The minimum radius of curvature of tendon ducts shall take into account the tendon size, duct type and shape, and the location relative to the stress anchorage; subject to the manufacturer's recommendations.\"");
      (*pPara) << _T(" The minimum curvatures are evaluated against the LRFD 7th Edition criteria.") << rptNewLine;
   }

   GET_IFACE2(pBroker, IDuctLimits, pDuctLimits);
   for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
   {
      CSegmentKey segmentKey(girderKey, segIdx);
      Float64 Rmin = pDuctLimits->GetSegmentTendonRadiusOfCurvatureLimit(segmentKey);
      (*pPara) << _T("Segment ") << LABEL_SEGMENT(segIdx) << _T(": The radius of curvature of segment tendon ducts shall not be less that ") << size.SetValue(Rmin) << rptNewLine;
   }

   Float64 Rmin = pDuctLimits->GetGirderTendonRadiusOfCurvatureLimit(girderKey);
   (*pPara) << _T("Girder: The radius of curvature of girder tendon ducts shall not be less that ") << size.SetValue(Rmin) << rptNewLine;
   (*pPara) << rptNewLine;


   Table* pTable = StyleManager::CreateDefaultTable(3);
   *pPara << pTable << rptNewLine;

   (*pTable)(0,0) << _T("Duct");
   (*pTable)(0,1) << COLHDR(_T("R"),LengthUnitTag,pDisplayUnits->GetSpanLengthUnit());
   (*pTable)(0,2) << _T("Status");

   RowIndexType row = pTable->GetNumberOfHeaderRows();
   for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
   {
      CSegmentKey segmentKey(girderKey, segIdx);
      
      const auto* pSegmentArtifact = pGirderArtifact->GetSegmentArtifact(segIdx);

      DuctIndexType nDucts = pSegmentTendonGeometry->GetDuctCount(segmentKey);
      for (DuctIndexType ductIdx = 0; ductIdx < nMaxSegmentDucts; ductIdx++, row++)
      {
         ColumnIndexType col = 0;

         (*pTable)(row, col++) << _T("Segment ") << LABEL_SEGMENT(segIdx) << _T(", Duct ") << LABEL_DUCT(ductIdx);

         if (ductIdx < nDucts)
         {
            const pgsDuctSizeArtifact* pDuctSizeArtifact = pSegmentArtifact->GetDuctSizeArtifact(ductIdx);

            Float64 r, rmin;
            pDuctSizeArtifact->GetRadiusOfCurvature(&r, &rmin);

            (*pTable)(row, col++) << radius.SetValue(r);

            if (pDuctSizeArtifact->PassedRadiusOfCurvature())
            {
               (*pTable)(row, col++) << RPT_PASS;
            }
            else
            {
               (*pTable)(row, col++) << RPT_FAIL;
            }
         }
         else
         {
            (*pTable)(row, col++) << _T("-");
            (*pTable)(row, col++) << _T("-");
         }
      } // next duct
   } // next segment

   for ( DuctIndexType ductIdx = 0; ductIdx < nGirderDucts; ductIdx++, row++ )
   {
      ColumnIndexType col = 0;
      const pgsDuctSizeArtifact* pDuctSizeArtifact = pGirderArtifact->GetDuctSizeArtifact(ductIdx);
      (*pTable)(row,col++) << _T("Girder Duct ") << LABEL_DUCT(ductIdx);

      Float64 r, rmin;
      pDuctSizeArtifact->GetRadiusOfCurvature(&r,&rmin);

      (*pTable)(row,col++) << radius.SetValue(r);

      if ( pDuctSizeArtifact->PassedRadiusOfCurvature() )
      {
         (*pTable)(row,col++) << RPT_PASS;
      }
      else
      {
         (*pTable)(row,col++) << RPT_FAIL;
      }
   } // next duct
}

void CDuctGeometryCheckTable::MakeCopy(const CDuctGeometryCheckTable& rOther)
{
   // Add copy code here...
}

void CDuctGeometryCheckTable::MakeAssignment(const CDuctGeometryCheckTable& rOther)
{
   MakeCopy( rOther );
}
