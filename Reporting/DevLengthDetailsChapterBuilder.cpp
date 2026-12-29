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
#include <Reporting\DevLengthDetailsChapterBuilder.h>

#include <IFace/Tools.h>
#include <EAF\EAFDisplayUnits.h>
#include <IFace\PrestressForce.h>
#include <IFace\Project.h>
#include <IFace\Bridge.h>
#include <IFace\Intervals.h>

#include <PsgLib\BridgeDescription2.h>

using namespace WBFL::Reporter;


// Some utility functions
Table* CreateDevelopmentTable(std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, bool is_LocationFactor)
{
   bool is_2015 = WBFL::LRFD::BDSManager::Edition::SeventhEditionWith2015Interims == WBFL::LRFD::BDSManager::GetEdition();
   bool is_2016 = WBFL::LRFD::BDSManager::Edition::SeventhEditionWith2016Interims <= WBFL::LRFD::BDSManager::GetEdition();

   ColumnIndexType nColumns = 8;
   if (is_LocationFactor)
   {
      nColumns += 3; // dist to bottom, lamda rl, lamda lw
   }
   else if ( is_2015 || is_2016 )
   {
      nColumns += 2; // lamda rl and lamda lw
   }

   Table* pTable = StyleManager::CreateDefaultTable( nColumns, _T(""));

   ColumnIndexType col=0;
   (*pTable)(0,col++) << _T("Bar Size");
   (*pTable)(0,col++) << COLHDR(Sub2(_T("A"),_T("b")),  AreaUnitTag, pDisplayUnits->GetAreaUnit() );
   (*pTable)(0,col++) << COLHDR(Sub2(_T("d"),_T("b")),  LengthUnitTag, pDisplayUnits->GetComponentDimUnit() );
   (*pTable)(0,col++) << COLHDR(RPT_FY,  StressUnitTag, pDisplayUnits->GetStressUnit() );
   (*pTable)(0,col++) << COLHDR(RPT_FC,  StressUnitTag, pDisplayUnits->GetStressUnit() );
   if (is_LocationFactor)
   {
      (*pTable)(0, col++) << COLHDR(_T("Distance from") << rptNewLine << _T("Bottom"), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
      (*pTable)(0, col++) << symbol(lambda) << Sub(_T("rl"));
      if (is_2016)
      {
         (*pTable)(0, col++) << symbol(lambda); // the development length is divided by lambda
      }
      else
      {
         (*pTable)(0, col++) << symbol(lambda) << Sub(_T("lw")); // the development length is multiplied by the lightweight factor
      }
   }
   else if (is_2016)
   {
      (*pTable)(0, col++) << symbol(lambda) << Sub(_T("rl"));
      (*pTable)(0, col++) << symbol(lambda);
   }
   else if (is_2015)
   {
      (*pTable)(0,col++) << symbol(lambda) << Sub(_T("rl"));
      (*pTable)(0,col++) << symbol(lambda) << Sub(_T("lw"));
   }
   (*pTable)(0,col++) << _T("Modification")<<rptNewLine<<_T("Factor");
   (*pTable)(0, col++) << COLHDR(Sub2(_T("l"), _T("db")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());
   (*pTable)(0, col++) << COLHDR(Sub2(_T("l"), _T("d")), LengthUnitTag, pDisplayUnits->GetComponentDimUnit());

   return pTable;
}

void WriteRowToDevelopmentTable(Table* pTable, RowIndexType row, const std::_tstring& barname, const WBFL::LRFD::REBARDEVLENGTHDETAILS& devDetails,
                                       AreaUnitValue& area, LengthUnitValue& length, StressUnitValue& stress, Scalar& scalar, bool is_LocationFactor)
{
   bool is_2015 = WBFL::LRFD::BDSManager::Edition::SeventhEditionWith2015Interims == WBFL::LRFD::BDSManager::GetEdition();
   bool is_2016 = WBFL::LRFD::BDSManager::Edition::SeventhEditionWith2016Interims <= WBFL::LRFD::BDSManager::GetEdition();

   ColumnIndexType col=0;
   (*pTable)(row,col++) << barname;
   (*pTable)(row,col++) << area.SetValue(devDetails.Ab);
   (*pTable)(row,col++) << length.SetValue(devDetails.db);
   (*pTable)(row,col++) << stress.SetValue(devDetails.fy);
   (*pTable)(row,col++) << stress.SetValue(devDetails.fc);
   if (is_LocationFactor)
   {
      (*pTable)(row, col++) << length.SetValue(devDetails.distFromBottom);
      (*pTable)(row, col++) << scalar.SetValue(devDetails.lambdaRl);
      (*pTable)(row, col++) << scalar.SetValue(devDetails.lambdaLw);
   }
   else if (is_2015 || is_2016 )
   {
      (*pTable)(row,col++) << scalar.SetValue(devDetails.lambdaRl);
      (*pTable)(row,col++) << scalar.SetValue(devDetails.lambdaLw);
   }
   (*pTable)(row,col++) << scalar.SetValue(devDetails.factor);
   (*pTable)(row, col++) << length.SetValue(devDetails.ldb);
   (*pTable)(row, col++) << length.SetValue(devDetails.ld);
}



CDevLengthDetailsChapterBuilder::CDevLengthDetailsChapterBuilder(bool bSelect) :
CPGSuperChapterBuilder(bSelect)
{
}

LPCTSTR CDevLengthDetailsChapterBuilder::GetName() const
{
   return TEXT("Transfer and Development Length Details");
}

Chapter* CDevLengthDetailsChapterBuilder::Build(const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec,Uint16 level) const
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

   Chapter* pChapter = CPGSuperChapterBuilder::Build(pRptSpec,level);

   GET_IFACE2(pBroker, IEAFDisplayUnits, pDisplayUnits);
   INIT_UV_PROTOTYPE(LengthUnitValue, length, pDisplayUnits->GetComponentDimUnit(), false);
   INIT_UV_PROTOTYPE(Length2UnitValue, area, pDisplayUnits->GetAreaUnit(), false);
   INIT_UV_PROTOTYPE(StressUnitValue, stress, pDisplayUnits->GetStressUnit(), false);

   Scalar scalar;
   scalar.SetFormat(WBFL::System::NumericFormatTool::Format::Fixed);
   scalar.SetWidth(6);
   scalar.SetPrecision(3);
   scalar.SetTolerance(1.0e-6);

   GET_IFACE2(pBroker, ILongRebarGeometry, pLongRebarGeometry);
   GET_IFACE2(pBroker, IBridgeDescription, pIBridgeDesc);

   GET_IFACE2_NOCHECK(pBroker, IIntervals, pIntervals); // only used if there are rebar in the girder
   GET_IFACE2(pBroker, IMaterials, pMaterials);

   GET_IFACE2(pBroker, IPretensionForce, pPSForce);

   GET_IFACE2(pBroker, IBridge, pBridge);
   std::vector<CGirderKey> vGirderKeys;
   pBridge->GetGirderline(girderKey, &vGirderKeys);
   for (const auto& thisGirderKey : vGirderKeys)
   {
      SegmentIndexType nSegments = pBridge->GetSegmentCount(thisGirderKey);
      for (SegmentIndexType segIdx = 0; segIdx < nSegments; segIdx++)
      {
         if (1 < nSegments)
         {
            Paragraph* pPara = new Paragraph;
            (*pChapter) << pPara;
            (*pPara) << bold(ON) << _T("Segment ") << LABEL_SEGMENT(segIdx) << bold(OFF) << rptNewLine;
         }

         CSegmentKey segmentKey(thisGirderKey, segIdx);

         if (pMaterials->GetSegmentConcreteType(segmentKey) == pgsTypes::UHPC)
         {
            // UHPC has a two level transfer length model
            // In the future regular LRFD may have this as well
            pPSForce->ReportTransferLengthDetails(segmentKey, pgsTypes::TransferLengthType::Minimum, pChapter);
            pPSForce->ReportTransferLengthDetails(segmentKey, pgsTypes::TransferLengthType::Maximum, pChapter);
         }
         else
         {
            pPSForce->ReportTransferLengthDetails(segmentKey, pgsTypes::TransferLengthType::Maximum, pChapter);
         }
         pPSForce->ReportDevelopmentLengthDetails(segmentKey, pChapter);


         ////////////////////////////////////////////////////////////
         // Development of longitudinal rebar in segments
         Paragraph* pParagraph = new Paragraph(StyleManager::GetHeadingStyle());
         *pChapter << pParagraph;

         (*pParagraph) << _T("Development length of longitudinal reinforcement") << rptNewLine;

         pParagraph = new Paragraph;
         *pChapter << pParagraph;

         (*pParagraph) << _T("AASHTO LRFD BDS ") << WBFL::LRFD::LrfdCw8th(_T("5.11.2.1"), _T("5.10.8.2.1"));
         if (pMaterials->GetSegmentConcreteType(segmentKey) == pgsTypes::PCI_UHPC)
         {
            (*pParagraph) << _T(" and PCI UHPC SDG E.10.3.1");
         }
         else if (pMaterials->GetSegmentConcreteType(segmentKey) == pgsTypes::UHPC)
         {
            (*pParagraph) << _T(" and GS 1.10.8.2.1");
         }
         (*pParagraph) << rptNewLine;

#pragma Reminder("UPDATE: need to report this for closure joint rebar also")

         const auto& rebarRows = pLongRebarGeometry->GetRebarLayout(segmentKey).GetRows();
         if (rebarRows.empty())
         {
            (*pParagraph) << _T("No longitudinal reinforcement defined") << rptNewLine;
         }
         else
         {
            if (pMaterials->GetSegmentConcreteType(segmentKey) == pgsTypes::PCI_UHPC)
            {
               (*pParagraph) << Image(std::_tstring(StyleManager::GetImagePath()) + _T("LongitudinalRebarDevelopment_PCIUHPC.png")) << rptNewLine;
            }
            else if (pMaterials->GetSegmentConcreteType(segmentKey) == pgsTypes::UHPC)
            {
               (*pParagraph) << Image(std::_tstring(StyleManager::GetImagePath()) + _T("LongitudinalRebarDevelopment_UHPC.png")) << rptNewLine;
            }
            else
            {
               if (WBFL::LRFD::BDSManager::Edition::TenthEdition2024 <= WBFL::LRFD::BDSManager::GetEdition())
               {
                   (*pParagraph) << rptNewLine << Equation(std::_tstring(StyleManager::GetImagePath()) + _T("LongitudinalRebarDevelopment_2024.png"), _T("l_d = l_{db} \\times \\lambda_{rl} \\times \\lambda_{cf} \\times \\lambda_{rc} \\\\ \\textit{in which:} \\hspace{5 mm}  l_{db} = 0.17 d_b \\left[ \\dfrac{{\\lambda_{er} f_y - \\frac{F_h} {A_b}}} {1.97 \\lambda {f'_c}^{0.25} }\\right]^2 \\\\ \\textit{where:} \\hspace{5 mm} \\lambda_{cf}=\\lambda_{rc}=\\lambda_{er} = 1.0, \\text{ and } F_h = 0.0")) << rptNewLine;
               }
               else if (WBFL::LRFD::BDSManager::Edition::SeventhEditionWith2016Interims <= WBFL::LRFD::BDSManager::GetEdition())
               {
                  (*pParagraph) << Image(std::_tstring(StyleManager::GetImagePath()) + _T("LongitudinalRebarDevelopment_2016.png")) << rptNewLine;
               }
               else if (WBFL::LRFD::BDSManager::Edition::SeventhEditionWith2015Interims == WBFL::LRFD::BDSManager::GetEdition())
               {
                  (*pParagraph) << Image(std::_tstring(StyleManager::GetImagePath()) + _T("LongitudinalRebarDevelopment_2015.png")) << rptNewLine;
               }
               else
               {
                  if (IS_US_UNITS(pDisplayUnits))
                  {
                     (*pParagraph) << Image(std::_tstring(StyleManager::GetImagePath()) + _T("LongitudinalRebarDevelopment_US.png")) << rptNewLine;
                  }
                  else
                  {
                     (*pParagraph) << Image(std::_tstring(StyleManager::GetImagePath()) + _T("LongitudinalRebarDevelopment_SI.png")) << rptNewLine;
                  }
                  // the pictures don't show the modification factors
                  (*pParagraph) << _T("The development length is multiplied by the modification factors of LRFD 5.11.2.1.2: ") << symbol(lambda) << Sub(_T("rl")) << _T(" is 1.4 for top bars, with more than 12 in (300 mm) of concrete cast below them, and ") << symbol(lambda) << Sub(_T("lw")) << _T(" is the factor for lightweight concrete.") << rptNewLine;
               }
            }

            if (pMaterials->GetSegmentConcreteType(segmentKey) == pgsTypes::UHPC)
            {
               (*pParagraph) << RPT_FC << _T(" shall not be taken as a value greater than 15.0 ksi for UHPC (GS 1.10.8.2.1)") << rptNewLine;
               (*pParagraph) << Sub2(symbol(lambda),_T("rl")) << _T(" is taken to be 1.0 for UHPC (GS 1.10.8.2.1)") << rptNewLine;
            }

            Table* pTable = CreateDevelopmentTable(pDisplayUnits, true);
            (*pParagraph) << pTable << rptNewLine;
   
            IntervalIndexType releaseIntervalIdx = pIntervals->GetPrestressReleaseInterval(segmentKey);
            Float64 fci = pMaterials->GetSegmentFc(segmentKey,releaseIntervalIdx);
            Float64 fc = pMaterials->GetSegmentFc28(segmentKey);
            pgsTypes::ConcreteType concType = pMaterials->GetSegmentConcreteType(segmentKey);
            bool hasFct = pMaterials->DoesSegmentConcreteHaveAggSplittingStrength(segmentKey);
            Float64 Fct = hasFct ? pMaterials->GetSegmentConcreteAggSplittingStrength(segmentKey) : 0.0;

            // Every row is reported. Rows with the same bars can have different development lengths, because it depends on the distance from the bottom.
            RowIndexType row(1);
            for (const auto& rebarRow : rebarRows)
            {
               const auto barname = rebarRow->GetBars().Rebar->GetName();

               // development length in fresh concrete
               WBFL::LRFD::REBARDEVLENGTHDETAILS devDetails = pLongRebarGeometry->GetSegmentRebarDevelopmentLengthDetails(segmentKey, *rebarRow, concType, fci, hasFct, Fct, false/*not epoxy coated*/, true/*meets cover requirements*/);
               WriteRowToDevelopmentTable(pTable, row, barname, devDetails, area, length, stress, scalar, true/*distance from bottom*/);
               row++;

               // development length in mature concrete
               devDetails = pLongRebarGeometry->GetSegmentRebarDevelopmentLengthDetails(segmentKey, *rebarRow, concType, fc, hasFct, Fct, false/*not epoxy coated*/, true/*meets cover requirements*/);
               WriteRowToDevelopmentTable(pTable, row, barname, devDetails, area, length, stress, scalar, true/*distance from bottom*/);
               row++;
            } // next row
         }// end if
      } // next segment
   } // next girder


   ////////////////////////////////////////////////////////////
   // Development of deck longitudinal rebar
   // Only report if explicit bars are defined (not if just As)
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CDeckDescription2* pDeck = pBridgeDesc->GetDeckDescription();

   Paragraph* pParagraph = new Paragraph(StyleManager::GetHeadingStyle());
   *pChapter << pParagraph;
   (*pParagraph) << _T("Development length of longitudinal reinforcement in deck slab") << rptNewLine;

   pParagraph = new Paragraph;
   *pChapter << pParagraph;

   (*pParagraph) << _T("AASHTO LRFD BDS ") << WBFL::LRFD::LrfdCw8th(_T("5.11.2.1"), _T("5.10.8.2.1"));
   (*pParagraph) << rptNewLine;

   pParagraph = new Paragraph;
   *pChapter << pParagraph;
   (*pParagraph) << _T("Primary reinforcement is assumed to be fully developed along their entire length.") << rptNewLine;

   const std::vector<CDeckRebarData::NegMomentRebarData> negMomRebarColl = pDeck->DeckRebarData.NegMomentRebar;
   if ( IsNonstructuralDeck(pDeck->GetDeckType()) || negMomRebarColl.empty() )
   {
      (*pParagraph) << _T("There is no deck, the deck is a nonstructural overlay, or there is no partial-length longitudinal rebar in the deck.") << rptNewLine;
   }
   else
   {
      (*pParagraph) << _T("Supplemental reinforcement specified using ")<<Sub2(_T("A"),_T("s")) << _T(" is assumed to be developed along their entire length.") << rptNewLine;

      Table* pTable = CreateDevelopmentTable(pDisplayUnits, false);
      (*pParagraph) << pTable << rptNewLine;

      // Need deck concrete properties for all
      Float64 fc = pMaterials->GetDeckFc28();
      pgsTypes::ConcreteType concType = pMaterials->GetDeckConcreteType();
      bool hasFct = pMaterials->DoesDeckConcreteHaveAggSplittingStrength();
      Float64 Fct = hasFct ? pMaterials->GetDeckConcreteAggSplittingStrength() : 0.0;

      std::set<Float64> diamSet; // only report unique bars

      RowIndexType row(1);
      std::vector<CDeckRebarData::NegMomentRebarData>::const_iterator iter(negMomRebarColl.begin());
      std::vector<CDeckRebarData::NegMomentRebarData>::const_iterator end(negMomRebarColl.end());
      for ( ; iter != end; iter++ )
      {
         const CDeckRebarData::NegMomentRebarData& rdata = *iter;

         WBFL::Materials::Rebar::Size size = rdata.RebarSize;
         if (size != WBFL::Materials::Rebar::Size::bsNone)
         {
            const auto* pRebar = WBFL::LRFD::RebarPool::GetInstance()->GetRebar(rdata.RebarType, rdata.RebarGrade, size);

            Float64 db = pRebar->GetNominalDimension();

            if (diamSet.end()==diamSet.find(db))
            {
               diamSet.insert(db);

               // remove metric from bar name
               std::_tstring barst(pRebar->GetName());
               std::size_t sit = barst.find(_T(" "));
               if (sit != std::_tstring::npos)
               {
                  barst.erase(sit, barst.size()-1);
               }

               WBFL::LRFD::REBARDEVLENGTHDETAILS devDetails = pLongRebarGeometry->GetDeckRebarDevelopmentLengthDetails(*pRebar, concType, fc, hasFct, Fct,false,true);

               WriteRowToDevelopmentTable(pTable, row, barst, devDetails, area, length, stress, scalar, false);
               row++;
            }
         }
      }
   }


   return pChapter;
}
