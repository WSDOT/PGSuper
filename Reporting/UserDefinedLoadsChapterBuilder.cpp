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
#include <Reporting\UserDefinedLoadsChapterBuilder.h>


#include <IFace/Tools.h>
#include <EAF/EAFDisplayUnits.h>
#include <IFace\Bridge.h>
#include <IFace\Project.h>

#include <PsgLib\PointLoadData.h>
#include <PsgLib\DistributedLoadData.h>
#include <PsgLib\MomentLoadData.h>

using namespace WBFL::Reporter;


CUserDefinedLoadsChapterBuilder::CUserDefinedLoadsChapterBuilder(bool bSelect, bool SimplifiedVersion) :
CPGSuperChapterBuilder(bSelect),
m_bSimplifiedVersion(SimplifiedVersion)
{
}

LPCTSTR CUserDefinedLoadsChapterBuilder::GetName() const
{
   return TEXT("User Defined Loads");
}

Chapter* CUserDefinedLoadsChapterBuilder::Build(const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec,Uint16 level) const
{
   auto pGdrRptSpec = std::dynamic_pointer_cast<const CGirderReportSpecification>(pRptSpec);
   auto pGdrLineRptSpec = std::dynamic_pointer_cast<const CGirderLineReportSpecification>(pRptSpec);

   std::shared_ptr<WBFL::EAF::Broker> pBroker;
   CGirderKey girderKey;

   if ( pGdrRptSpec )
   {
      pBroker = pGdrRptSpec->GetBroker();
      girderKey = pGdrRptSpec->GetGirderKey();
   }
   else
   {
      pBroker = pGdrLineRptSpec->GetBroker();
      girderKey = pGdrLineRptSpec->GetGirderKey();
   }

   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   Chapter* pChapter = CPGSuperChapterBuilder::Build(pRptSpec,level);

   GET_IFACE2(pBroker,IBridge,pBridge);
   GroupIndexType nGroups = pBridge->GetGirderGroupCount();
   GroupIndexType firstGroupIdx = (girderKey.groupIndex == ALL_GROUPS ? 0 : girderKey.groupIndex);
   GroupIndexType lastGroupIdx  = (girderKey.groupIndex == ALL_GROUPS ? nGroups-1 : firstGroupIdx);

   for ( GroupIndexType grpIdx = firstGroupIdx; grpIdx <= lastGroupIdx; grpIdx++ )
   {
      GirderIndexType nGirders = pBridge->GetGirderCount(grpIdx);
      GirderIndexType firstGirderIdx = (girderKey.girderIndex == ALL_GIRDERS ? 0 : pBridge->GetGirderInLine(girderKey.girderIndex,grpIdx).girderIndex);
      GirderIndexType lastGirderIdx  = (girderKey.girderIndex == ALL_GIRDERS ? nGirders-1 : firstGirderIdx);

      SpanIndexType firstSpanIdx,lastSpanIdx;
      pBridge->GetGirderGroupSpans(grpIdx,&firstSpanIdx,&lastSpanIdx);

      for ( SpanIndexType spanIdx = firstSpanIdx; spanIdx <= lastSpanIdx; spanIdx++ )
      {
         for ( GirderIndexType gdrIdx = firstGirderIdx; gdrIdx <= lastGirderIdx; gdrIdx++ )
         {
            Paragraph* pParagraph;

            CSpanKey spanKey(spanIdx,gdrIdx);

            // Only print span and girder if we are in a multi span or multi girder loop
            if (lastSpanIdx != firstSpanIdx || lastGirderIdx != firstGirderIdx)
            {
               pParagraph = new Paragraph(StyleManager::GetHeadingStyle());
               *pChapter << pParagraph;
               *pParagraph << _T("Span ") << LABEL_SPAN(spanIdx) << _T(" Girder ") << LABEL_GIRDER(gdrIdx) << rptNewLine;
            }

            pParagraph = new Paragraph;
            *pChapter << pParagraph;
            *pParagraph << _T("Locations are measured from left support.") << rptNewLine;

            // tables of details - point loads first
            Paragraph* ppar1 = CreatePointLoadTable(pBroker, spanKey, pDisplayUnits, level, m_bSimplifiedVersion);
            *pChapter << ppar1;

            // distributed loads
            ppar1 = CreateDistributedLoadTable(pBroker, spanKey, pDisplayUnits, level, m_bSimplifiedVersion);
            *pChapter << ppar1;

            // moments loads
            ppar1 = CreateMomentLoadTable(pBroker, spanKey, pDisplayUnits, level, m_bSimplifiedVersion);
            *pChapter << ppar1;
         } // gdrIdx
      } // spanIdx
   } // groupIdx

   return pChapter;
}


Paragraph* CUserDefinedLoadsChapterBuilder::CreatePointLoadTable(std::shared_ptr<WBFL::EAF::Broker> pBroker,
                           const CSpanKey& spanKey,
                           std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,
                           Uint16 level, bool bSimplifiedVersion)
{
   USES_CONVERSION;
   Paragraph* pParagraph = new Paragraph();

   INIT_UV_PROTOTYPE( LengthUnitValue,    location,   pDisplayUnits->GetSpanLengthUnit(),  true );
   INIT_UV_PROTOTYPE( ForceUnitValue,   force,   pDisplayUnits->GetGeneralForceUnit(), false );
   INIT_SCALAR_PROTOTYPE(Percentage, percentage, pDisplayUnits->GetPercentageFormat());

   ASSERT_SPAN_KEY(spanKey);
   GET_IFACE2(pBroker, IBridge, pBridge);
   GroupIndexType grpIdx = pBridge->GetGirderGroupIndex(spanKey.spanIndex);
   CGirderKey girderKey(grpIdx,spanKey.girderIndex);
   ASSERT_GIRDER_KEY(girderKey);

   GET_IFACE2(pBroker, IUserDefinedLoadData, pUdl);
   std::vector<CPointLoadData> vLoads = pUdl->GetPointLoads(spanKey);
   if (0 < vLoads.size())
   {
      GET_IFACE2(pBroker, IEventMap, pEventMap);

      Table* table = StyleManager::CreateDefaultTable(5, _T("Point Loads"));

      table->SetColumnStyle(0, StyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
      table->SetStripeRowColumnStyle(0, StyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

      table->SetColumnStyle(4, StyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
      table->SetStripeRowColumnStyle(4, StyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

      *pParagraph << table;

      ColumnIndexType col = 0;
      (*table)(0, col++) << _T("Event");
      (*table)(0, col++) << _T("Load") << rptNewLine << _T("Case");
      (*table)(0, col++) << _T("Location");
      (*table)(0, col++) << COLHDR(_T("Magnitude"), ForceUnitTag, pDisplayUnits->GetShearUnit());
      (*table)(0, col++) << _T("Description");

      RowIndexType row = table->GetNumberOfHeaderRows();

      for ( const auto& load : vLoads)
      {
         col = 0;
         EventIndexType eventIdx = pUdl->GetPointLoadEventIndex(load.m_ID);

         std::_tstring strEventName(pEventMap->GetEventName(eventIdx));
         std::_tstring strLoadCaseName(UserLoads::GetLoadCaseName(load.m_LoadCase));

         (*table)(row, col++) << strEventName;
         (*table)(row, col++) << strLoadCaseName;

         if (load.m_Fractional)
         {
            (*table)(row, col++) << percentage.SetValue(load.m_Location);
         }
         else
         {
            (*table)(row, col++) << location.SetValue(load.m_Location);
         }

         (*table)(row, col++) << force.SetValue(load.m_Magnitude);
         (*table)(row, col++) << load.m_Description;

         row++;
      }
   }
   else
   {
      if (!bSimplifiedVersion)
      {
         *pParagraph << _T("Point loads were not defined for this girder") << rptNewLine;
      }
   }

   return pParagraph;
}

Paragraph* CUserDefinedLoadsChapterBuilder::CreateDistributedLoadTable(std::shared_ptr<WBFL::EAF::Broker> pBroker,
                           const CSpanKey& spanKey,
                           std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,
                           Uint16 level, bool bSimplifiedVersion)
{
   Paragraph* pParagraph = new Paragraph();

   INIT_UV_PROTOTYPE(LengthUnitValue, location, pDisplayUnits->GetSpanLengthUnit(), true);
   INIT_UV_PROTOTYPE(ForcePerLengthUnitValue, force, pDisplayUnits->GetForcePerLengthUnit(), false);
   INIT_SCALAR_PROTOTYPE(Percentage, percentage, pDisplayUnits->GetPercentageFormat());

   GET_IFACE2(pBroker, IBridge, pBridge);
   Float64 span_length = pBridge->GetSpanLength(spanKey.spanIndex, spanKey.girderIndex);

   ASSERT_SPAN_KEY(spanKey);
   GroupIndexType grpIdx = pBridge->GetGirderGroupIndex(spanKey.spanIndex);
   CGirderKey girderKey(grpIdx,spanKey.girderIndex);
   ASSERT_GIRDER_KEY(girderKey);

   GET_IFACE2(pBroker, IUserDefinedLoadData, pUdl);
   std::vector<CDistributedLoadData> vLoads = pUdl->GetDistributedLoads(spanKey);
   if (0 < vLoads.size() )
   {
      GET_IFACE2(pBroker, IEventMap, pEventMap);

      Table* table = StyleManager::CreateDefaultTable(7, _T("Distributed Loads"));

      table->SetColumnStyle(0, StyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
      table->SetStripeRowColumnStyle(0, StyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

      table->SetColumnStyle(6, StyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
      table->SetStripeRowColumnStyle(6, StyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

      *pParagraph << table;

      ColumnIndexType col = 0;
      (*table)(0, col++) << _T("Event");
      (*table)(0, col++) << _T("Load") << rptNewLine << _T("Case");
      (*table)(0, col++) << _T("Start") << rptNewLine << _T("Location");
      (*table)(0, col++) << _T("End") << rptNewLine << _T("Location");
      (*table)(0, col++) << COLHDR(_T("Start") << rptNewLine << _T("Magnitude"), ForcePerLengthUnitTag, pDisplayUnits->GetForcePerLengthUnit());
      (*table)(0, col++) << COLHDR(_T("End") << rptNewLine << _T("Magnitude"), ForcePerLengthUnitTag, pDisplayUnits->GetForcePerLengthUnit());
      (*table)(0, col++) << _T("Description");

      RowIndexType row = table->GetNumberOfHeaderRows();

      for ( const auto& load : vLoads)
      {
         col = 0;

         EventIndexType eventIdx = pUdl->GetDistributedLoadEventIndex(load.m_ID);

         std::_tstring strEventName(pEventMap->GetEventName(eventIdx));
         std::_tstring strLoadCaseName(UserLoads::GetLoadCaseName(load.m_LoadCase));

         (*table)(row, col++) << strEventName;
         (*table)(row, col++) << strLoadCaseName;

         if (load.m_Fractional)
         {
            if (load.m_Type == UserLoads::Uniform)
            {
               (*table)(row, col++) << percentage.SetValue(0.0);
               (*table)(row, col++) << percentage.SetValue(1.0);
            }
            else
            {
               (*table)(row, col++) << percentage.SetValue(load.m_StartLocation);
               (*table)(row, col++) << percentage.SetValue(load.m_EndLocation);
            }
         }
         else
         {
            if (load.m_Type == UserLoads::Uniform)
            {
               (*table)(row, col++) << location.SetValue(0.0);
               (*table)(row, col++) << location.SetValue(span_length);
            }
            else
            {
               (*table)(row, col++) << location.SetValue(load.m_StartLocation);
               (*table)(row, col++) << location.SetValue(load.m_EndLocation);
            }
         }

         if (load.m_Type == UserLoads::Uniform)
         {
            (*table)(row, col++) << force.SetValue(load.m_WStart);
            (*table)(row, col++) << force.SetValue(load.m_WStart);
         }
         else
         {
            (*table)(row, col++) << force.SetValue(load.m_WStart);
            (*table)(row, col++) << force.SetValue(load.m_WEnd);
         }
         (*table)(row, col++) << load.m_Description;

         row++;
      }
   }
   else
   {
      if (!bSimplifiedVersion)
      {
         *pParagraph << _T("Distributed loads were not defined for this girder") << rptNewLine;
      }
   }

   return pParagraph;
}


Paragraph* CUserDefinedLoadsChapterBuilder::CreateMomentLoadTable(std::shared_ptr<WBFL::EAF::Broker> pBroker,
                           const CSpanKey& spanKey,
                           std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,
                           Uint16 level, bool bSimplifiedVersion)
{
   Paragraph* pParagraph = new Paragraph();

   INIT_UV_PROTOTYPE(LengthUnitValue, location, pDisplayUnits->GetSpanLengthUnit(), true);
   INIT_UV_PROTOTYPE( MomentUnitValue,   moment,   pDisplayUnits->GetMomentUnit(), false );
   INIT_SCALAR_PROTOTYPE(Percentage, percentage, pDisplayUnits->GetPercentageFormat());

   ASSERT_SPAN_KEY(spanKey);
   GET_IFACE2(pBroker, IBridge, pBridge);
   GroupIndexType grpIdx = pBridge->GetGirderGroupIndex(spanKey.spanIndex);
   CGirderKey girderKey(grpIdx,spanKey.girderIndex);
   ASSERT_GIRDER_KEY(girderKey);

   GET_IFACE2(pBroker, IUserDefinedLoadData, pUdl);
   std::vector<CMomentLoadData> vLoads = pUdl->GetMomentLoads(spanKey);
   if (0 < vLoads.size())
   {
      GET_IFACE2(pBroker, IEventMap, pEventMap);

      Table* table = StyleManager::CreateDefaultTable(5, _T("End Moments"));

      *pParagraph << table;

      table->SetColumnStyle(0, StyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
      table->SetStripeRowColumnStyle(0, StyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

      table->SetColumnStyle(4, StyleManager::GetTableCellStyle(CB_NONE | CJ_LEFT));
      table->SetStripeRowColumnStyle(4, StyleManager::GetTableStripeRowCellStyle(CB_NONE | CJ_LEFT));

      ColumnIndexType col = 0;
      (*table)(0, col++) << _T("Event");
      (*table)(0, col++) << _T("Load") << rptNewLine << _T("Case");
      (*table)(0, col++) << _T("Location");
      (*table)(0, col++) << COLHDR(_T("Magnitude"), MomentUnitTag, pDisplayUnits->GetMomentUnit());
      (*table)(0, col++) << _T("Description");

      RowIndexType row = table->GetNumberOfHeaderRows();

      for ( const auto& load : vLoads)
      {
         col = 0;
         EventIndexType eventIdx = pUdl->GetMomentLoadEventIndex(load.m_ID);

         std::_tstring strEventName(pEventMap->GetEventName(eventIdx));
         std::_tstring strLoadCaseName(UserLoads::GetLoadCaseName(load.m_LoadCase));

         (*table)(row, col++) << strEventName;
         (*table)(row, col++) << strLoadCaseName;

         if (IsZero(load.m_Location))
         {
            (*table)(row, col++) << _T("Start of span");
         }
         else
         {
            (*table)(row, col++) << _T("End of span");
         }

         (*table)(row, col++) << moment.SetValue(load.m_Magnitude);
         (*table)(row, col++) << load.m_Description;

         row++;
      }
   }
   else
   {
      if (!bSimplifiedVersion)
      {
         *pParagraph << _T("Moment loads were not defined for this girder") << rptNewLine;
      }
   }

   return pParagraph;
}

