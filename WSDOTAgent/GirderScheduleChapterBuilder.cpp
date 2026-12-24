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
#include "GirderScheduleChapterBuilder.h"
#include <PGSuperTypes.h>

#include <Reporting\SpanGirderReportSpecification.h>
#include <PsgLib\PointOfInterest.h>
#include <PsgLib\BridgeDescription2.h>

#include <IFace/Tools.h>
#include <EAF\EAFDisplayUnits.h>
#include <IFace\AnalysisResults.h>
#include <IFace\Bridge.h>
#include <IFace\Intervals.h>
#include <IFace\Artifact.h>
#include <IFace\Project.h>
#include <IFace\BeamFactory.h>
#include <IFace\GirderHandling.h>
#include <IFace/PointOfInterest.h>

#include <PgsExt\GirderArtifact.h>

#include <psgLib\SpecLibraryEntry.h>
#include <psgLib/CreepCriteria.h>
#include <psgLib/LimitsCriteria.h>
#include <psgLib/SlabOffsetCriteria.h>
#include <psgLib/GirderLibraryEntry.h>
#include "GirderScheduleData.h"
#include "GirderScheduleDimensions.h"

#include <psgLib\ConnectionLibraryEntry.h>

#include <WBFLCogo.h>

#include <Plugins\BeamFamilyCLSID.h>

#if defined _DEBUG
#include <IFace\DocumentType.h>
#endif


CGirderScheduleChapterBuilder::CGirderScheduleChapterBuilder(bool bSelect) :
CPGSuperChapterBuilder(bSelect)
{
}

LPCTSTR CGirderScheduleChapterBuilder::GetName() const
{
   return TEXT("Girder Schedule");
}

rptChapter* CGirderScheduleChapterBuilder::Build(
    const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec, Uint16 level) const
{
   auto pGdrRptSpec = std::dynamic_pointer_cast<const CGirderReportSpecification>(pRptSpec);
   auto pBroker = pGdrRptSpec->GetBroker();
   const CGirderKey& girderKey( pGdrRptSpec->GetGirderKey() );

   rptChapter* pChapter = CPGSuperChapterBuilder::Build(pRptSpec,level);

#if defined _DEBUG
   GET_IFACE2(pBroker,IDocumentType,pDocType);
   ATLASSERT(pDocType->IsPGSuperDocument());
   // This chapter builder assumes a precast girder bridge
   // it must be updated for use with PGSplice.
#endif
   GET_IFACE2(pBroker,IBridgeDescription,pIBridgeDesc);
   const CBridgeDescription2* pBridgeDesc = pIBridgeDesc->GetBridgeDescription();
   const CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(girderKey.groupIndex);
   const CSplicedGirderData* pGirder = pGroup->GetGirder(girderKey.girderIndex);
   const CSegmentKey segmentKey(pGirder->GetSegment(0)->GetSegmentKey());

   GET_IFACE2(pBroker,IEAFDisplayUnits,pDisplayUnits);

   const GirderLibraryEntry* pGdrLibEntry = pGirder->GetGirderLibraryEntry();
   auto factory = pGdrLibEntry->GetBeamFactory();
   CLSID familyCLSID = factory->GetFamilyCLSID();
   if ( CLSID_WFBeamFamily != familyCLSID && CLSID_UBeamFamily != familyCLSID && CLSID_DeckBulbTeeBeamFamily != familyCLSID && CLSID_SlabBeamFamily != familyCLSID )
   {
      rptParagraph* pPara = new rptParagraph;
      *pPara << _T("WSDOT girder schedules can only be created for WF, U, Slab, and Deck Bulb Tee sections") << rptNewLine;
      *pChapter << pPara;
      return pChapter;
   }

   if ( !factory->IsSymmetric(segmentKey) )
   {
      rptParagraph* pPara = new rptParagraph;
      *pPara << _T("WSDOT girder schedules can only be created for constant depth sections.") << rptNewLine;
      *pChapter << pPara;
      return pChapter;
   }

   GET_IFACE2( pBroker, IStrandGeometry, pStrandGeometry );
   if ( CLSID_SlabBeamFamily == familyCLSID && 0 < pStrandGeometry->GetStrandCount(segmentKey,pgsTypes::Harped) )
   {
      rptParagraph* pPara = new rptParagraph;
      *pPara << _T("Cannot create girder schedule. WSDOT Slab Beams do not use harped strands and this girder has harped strands") << rptNewLine;
      *pChapter << pPara;
      return pChapter;
   }


   GET_IFACE2(pBroker,IArtifact,pIArtifact);
   const pgsGirderArtifact* pArtifact = pIArtifact->GetGirderArtifact(girderKey);

   if( pArtifact->Passed() )
   {
      rptParagraph* pPara = new rptParagraph;
      *pChapter << pPara;
      *pPara << color(Green) << _T("The Specification Check was Successful") << color(Black) << rptNewLine;
   }
   else
   {
      rptParagraph* pPara = new rptParagraph;
      *pChapter << pPara;
      *pPara << color(Red) << _T("The Specification Check Was Not Successful") << color(Black) << rptNewLine;
   }

   INIT_UV_PROTOTYPE( rptStressUnitValue, stress,         pDisplayUnits->GetStressUnit(),        true );
   INIT_UV_PROTOTYPE( rptAngleUnitValue,  angle,          pDisplayUnits->GetAngleUnit(),         true );
   INIT_UV_PROTOTYPE( rptMomentPerAngleUnitValue, spring,   pDisplayUnits->GetMomentPerAngleUnit(), true );


   rptParagraph* p = new rptParagraph;
   *pChapter << p;

   GET_IFACE2( pBroker, ISpecification, pSpec );
   const auto& slab_offset_criteria = pSpec->GetSlabOffsetCriteria();

   using Dimension = CGirderScheduleDimensions::Dimension;
   const CGirderScheduleDimensions dimensions(IS_US_UNITS(pDisplayUnits), pDisplayUnits->GetComponentDimUnit(), pDisplayUnits->GetSpanLengthUnit(),
      [&slab_offset_criteria](Float64 slabOffset) { return slab_offset_criteria.RoundSlabOffset(slabOffset); }, slab_offset_criteria.SlabOffsetTolerance);

   const auto data = CGirderScheduleData::Create(pBroker, girderKey, familyCLSID, dimensions);

   auto report_dimension = [&](rptRcTable& table, RowIndexType row, Dimension dimension, const std::optional<Float64>& value, LPCTSTR strNone)
      {
         if (value.has_value())
            table(row, 1) << dimensions.GetReportContent(dimension, value.value());
         else
            table(row, 1) << strNone;
      };

   rptRcTable* pTable = rptStyleManager::CreateTableNoHeading(2);
   *p << pTable;

   RowIndexType row = 0;
   (*pTable)(row,0) << _T("Span");
   (*pTable)(row,1) << LABEL_SPAN(girderKey.groupIndex);

   (*pTable)(++row,0) << _T("Girder");
   (*pTable)(row  ,1) << LABEL_GIRDER(girderKey.girderIndex);

   if ( data.bIsSlab )
   {
      (*pTable)(++row,0) << _T("Girder Height, H");
      (*pTable)(row,1) << dimensions.GetReportContent(Dimension::GirderHeight, data.Hg.value());

      (*pTable)(++row, 0) << _T("Girder Width, W");
      (*pTable)(row, 1) << dimensions.GetReportContent(Dimension::GirderWidth, data.topWidth.value());
   }
   else
   {
      (*pTable)(++row,0) << _T("Girder Series");
      (*pTable)(row,  1) << data.girderSeries;

      if (data.topWidth.has_value())
      {
         (*pTable)(++row, 0) << _T("W");
         (*pTable)(row, 1) << dimensions.GetReportContent(Dimension::TopFlangeWidth, data.topWidth.value());
      }
   }

   (*pTable)(++row,0) << _T("Plan Length (Along Girder Grade)");
   (*pTable)(row  ,1) << dimensions.GetReportContent(Dimension::PlanLength, data.planLength);

   if ( familyCLSID == CLSID_WFBeamFamily )
   {
      // only applies to WF sections
      (*pTable)(++row,0) << _T("Intermediate Diaphragm Type");
      (*pTable)(row,  1) << _T("**");
   }

   (*pTable)(++row,0) << _T("End 1 Type");
   (*pTable)(row  ,1) << _T("*");

   (*pTable)(++row,0) << _T("End 2 Type");
   (*pTable)(row  ,1) << _T("*");

   (*pTable)(++row,0) << Sub2(_T("L"),_T("d"));
   (*pTable)(row,  1) << _T("***");

   (*pTable)(++row,0) << Sub2(symbol(theta),_T("1"));
   (*pTable)(row  ,1) << angle.SetValue(data.skewAngle[pgsTypes::metStart]);

   (*pTable)(++row,0) << Sub2(symbol(theta),_T("2"));
   (*pTable)(row  ,1) << angle.SetValue(data.skewAngle[pgsTypes::metEnd]);

   if (!data.bIsSlab)
   {
      (*pTable)(++row,0) << Sub2(_T("P"),_T("1"));
      report_dimension(*pTable, row, Dimension::BearingDistance, data.bearingDistance[pgsTypes::metStart], _T("-"));

      (*pTable)(++row,0) << Sub2(_T("P"),_T("2"));
      report_dimension(*pTable, row, Dimension::BearingDistance, data.bearingDistance[pgsTypes::metEnd], _T("-"));
   }

   (*pTable)(++row,0) << RPT_FC << _T(" (at 28 days)");
   (*pTable)(row  ,1) << stress.SetValue(data.fc);

   (*pTable)(++row,0) << RPT_FCI << _T(" (at Release)");
   (*pTable)(row  ,1) << stress.SetValue(data.fci);


   if ( data.bCanReportPrestressInformation )
   {
      (*pTable)(++row,0) << _T("Number of Straight Strands");
      (*pTable)(row  ,1) << data.Ns;

      if ( CLSID_SlabBeamFamily != familyCLSID )
      {
         if ( data.nDebonded != 0 )
         {
            (*pTable)(row,1) << _T(" (") << data.nDebonded << _T(" debonded)");
         }

         (*pTable)(++row,0) << _T("Number of Harped Strands");
         (*pTable)(row  ,1) << data.Nh;
      }

      if ( 0 < data.nMaxTemporary )
      {
         (*pTable)(++row,0) << _T("Number of Temporary Strands");

         switch ( data.temporaryStrandUsage )
         {
         case pgsTypes::ttsPTAfterLifting:
            (*pTable)(row,0) << rptNewLine << _T("Temporary strands post-tensioned immediately after lifting");
            break;

         case pgsTypes::ttsPTBeforeShipping:
            (*pTable)(row,0) << rptNewLine << _T("Temporary strands post-tensioned immediately before shipping");
            break;
         }

         (*pTable)(row  ,1) << data.Nt;
      }
   }
   else
   {
      (*pTable)(++row,0) << _T("Number of Straight Strands");
      (*pTable)(row  ,1) << _T("#");

      if ( CLSID_SlabBeamFamily != familyCLSID )
      {
         (*pTable)(++row,0) << _T("Number of Harped Strands");
         (*pTable)(row  ,1) << _T("#");
      }

      (*pTable)(++row,0) << _T("Number of Temporary Strands");
      (*pTable)(row  ,1) << _T("#");
   }

   auto report_strand_location = [&](const std::optional<Float64>& value)
      {
         if (value.has_value())
            (*pTable)(row, 1) << dimensions.GetReportContent(Dimension::StrandLocation, value.value());
         else
            (*pTable)(row, 1) << RPT_NA;
      };

   (*pTable)(++row,0) << _T("E");
   report_strand_location(data.E);

   if ( !data.bIsSlab )
   {
      (*pTable)(++row,0) << Sub2(_T("F"),_T("C.L."));
      report_strand_location(data.Fcl);

      (*pTable)(++row,0) << Sub2(_T("F"),_T("o"));
      report_strand_location(data.Fo);
   }

   // Strand Extensions
   for (auto end : { pgsTypes::metStart, pgsTypes::metEnd })
   {
      (*pTable)(++row,0) << (end == pgsTypes::metStart ? _T("Straight Strands to Extend, End 1") : _T("Straight Strands to Extend, End 2"));
      for (auto strandIdx : data.extendedStrands[end])
      {
         (*pTable)(row,1) << _T(" ") << (strandIdx+1);
      }

      if (data.extendedStrands[end].empty())
      {
         (*pTable)(row,1) << _T("");
      }
   }

   if ( data.bIsSlab )
   {
      // Debonding for slab beams
      pTable->SetColumnSpan(++row,0,2);
      (*pTable)(row,0) << _T("Straight Strands to Debond");

      if ( data.debondResult < 0 )
      {
         for ( int i = 0; i < 3; i++ )
         {
            pTable->SetColumnSpan(++row,0,2);
            (*pTable)(row,0) << _T("Group ") << (i+1);

            (*pTable)(++row,0) << _T("Strands to Debond");
            (*pTable)(row,1) << _T("%");
            (*pTable)(++row,0) << _T("Sleeved Length at Ends to Prevent Bond");
            (*pTable)(row,1) << _T("%");
         }
      }
      else
      {
         int groupCount = 0;
         for (const auto& dbInfo : data.debondInfo)
         {
            groupCount++;
            pTable->SetColumnSpan(++row,0,2);
            (*pTable)(row,0) << _T("Group ") << groupCount;

            (*pTable)(++row,0) << _T("Strands to Debond");
            for (auto strandIdx : dbInfo.Strands)
            {
               (*pTable)(row,1) << _T(" ") << (strandIdx+1);
            }

            (*pTable)(++row,0) << _T("Sleeved Length at Ends to Prevent Bond");
            (*pTable)(row,1) << dimensions.GetReportContent(Dimension::DebondLength, dbInfo.Length);
         }

         for ( int i = groupCount; i < 3; i++ )
         {
            pTable->SetColumnSpan(++row,0,2);
            (*pTable)(row,0) << _T("Group ") << (i+1);

            (*pTable)(++row,0) << _T("Strands to Debond");
            (*pTable)(row,1) << _T("-");
            (*pTable)(++row,0) << _T("Sleeved Length at Ends to Prevent Bond");
            (*pTable)(row,1) << _T("-");
         }
      }
   }

   if (data.slabOffset[pgsTypes::metStart].has_value())
   {
      if (data.bOneSlabOffset)
      {
         (*pTable)(++row, 0) << _T("\"A\" Dimension at CL Bearings");
         (*pTable)(row, 1) << dimensions.GetReportContent(Dimension::SlabOffset, data.slabOffset[pgsTypes::metStart].value());
      }
      else
      {
         (*pTable)(++row, 0) << _T("\"A\" Dimension at CL Bearing End 1");
         (*pTable)(row, 1) << dimensions.GetReportContent(Dimension::SlabOffset, data.slabOffset[pgsTypes::metStart].value());

         (*pTable)(++row, 0) << _T("\"A\" Dimension at CL Bearing End 2");
         (*pTable)(row, 1) << dimensions.GetReportContent(Dimension::SlabOffset, data.slabOffset[pgsTypes::metEnd].value());
      }
   }

   if (data.screedCamber.has_value())
   {
      (*pTable)(++row, 0) << _T("Screed Camber, C at mid-span");
      (*pTable)(row, 1) << dimensions.GetReportContent(Dimension::Camber, data.screedCamber.value());
   }

   (*pTable)(++row,0) << _T("Lower bound @ ")<< data.minDays<<_T(" days");
   if ( data.lowerBoundCamber < 0 )
   {
      (*pTable)(row,1) << color(Red) << dimensions.GetReportContent(Dimension::Camber, data.lowerBoundCamber) << color(Black);
   }
   else
   {
      (*pTable)(row,1) << dimensions.GetReportContent(Dimension::Camber, data.lowerBoundCamber);
   }

   (*pTable)(++row,0) << _T("Upper bound @ ")<< data.maxDays<<_T(" days");
   if ( data.upperBoundCamber < 0 )
   {
      (*pTable)(row,1) << color(Red) << dimensions.GetReportContent(Dimension::Camber, data.upperBoundCamber) << color(Black);
   }
   else
   {
      (*pTable)(row,1) << dimensions.GetReportContent(Dimension::Camber, data.upperBoundCamber);
   }

   // Stirrups
   for (std::size_t i = 0; i < data.stirrupZones.size(); i++)
   {
      const auto& zone = data.stirrupZones[i];
      (*pTable)(++row,0) << (_T("Zone ") + std::to_tstring(i + 1) + _T(" Spacing"));
      if (data.stirrupResult < 0)
         (*pTable)(row,1) << _T("###");
      else
         (*pTable)(row,1) << dimensions.GetReportContent(Dimension::StirrupSpacing, zone.spacing);

      (*pTable)(++row,0) << (_T("Zone ") + std::to_tstring(i + 1) + _T(" Length"));
      if (data.stirrupResult < 0)
         (*pTable)(row,1) << _T("###");
      else
         (*pTable)(row,1) << dimensions.GetReportContent(Dimension::StirrupZoneLength, zone.length);
   }

   // Stirrup Height, H1 (Hg + "A" + 3")
   if (data.stirrupHeight[pgsTypes::metStart].has_value())
   {
      if (data.bOneSlabOffset)
      {
         (*pTable)(++row,0) << _T("H1 (##)");
         (*pTable)(row,  1) << dimensions.GetReportContent(Dimension::StirrupHeight, data.stirrupHeight[pgsTypes::metStart].value());
      }
      else
      {
         (*pTable)(++row,0) << _T("H1 at End 1 (##)");
         (*pTable)(row,  1) << dimensions.GetReportContent(Dimension::StirrupHeight, data.stirrupHeight[pgsTypes::metStart].value());

         (*pTable)(++row,0) << _T("H1 at End 2 (##)");
         (*pTable)(row,  1) << dimensions.GetReportContent(Dimension::StirrupHeight, data.stirrupHeight[pgsTypes::metEnd].value());
      }
   }

   if (data.shippingDeflection.has_value())
   {
      (*pTable)(++row,0) << _T("Maximum midspan vertical deflection, shipping");
      if (!IsZero(data.precamber))
      {
         (*pTable)(row, 0) << rptNewLine << _T("(including ") << dimensions.GetReportContent(Dimension::Camber, data.precamber) << _T(" of precamber)");
      }
      (*pTable)(row,  1) << dimensions.GetReportContent(Dimension::Camber, data.shippingDeflection.value());
   }

   if (data.liftingLoopLocation.has_value())
   {
      (*pTable)(++row,0) << _T("Location of Lifting Loops, L");
      (*pTable)(row  ,1) << dimensions.GetReportContent(Dimension::LiftingLoopLocation, data.liftingLoopLocation.value());
   }

   if (data.leadingOverhang.has_value())
   {
      (*pTable)(++row,0) << _T("Location of Lead Shipping Support, ") << Sub2(_T("L"),_T("1"));
      (*pTable)(row  ,1) << dimensions.GetReportContent(Dimension::ShippingSupport, data.leadingOverhang.value());

      (*pTable)(++row,0) << _T("Location of Trailing Shipping Support, ") << Sub2(_T("L"),_T("2"));
      (*pTable)(row  ,1) << dimensions.GetReportContent(Dimension::ShippingSupport, data.trailingOverhang.value());

      (*pTable)(++row,0) << _T("Minimum shipping support rotational spring constant, ") << Sub2(_T("K"),symbol(theta));
      if (data.rollStiffness.has_value())
         (*pTable)(row,  1) << spring.SetValue(data.rollStiffness.value());
      else
         (*pTable)(row,  1) << _T("++");

      (*pTable)(++row,0) << _T("Minimum shipping support cntr-to-cntr wheel spacing, ") << Sub2(_T("W"),_T("cc"));
      report_dimension(*pTable, row, Dimension::WheelSpacing, data.wheelSpacing, _T("++"));
   }

   using SagWarning = CGirderScheduleData::SagWarning;
   if (data.sagWarning != SagWarning::None)
   {
      p = new rptParagraph;
      *pChapter << p;
      *p << color(Red);
      switch (data.sagWarning)
      {
      case SagWarning::FinalCamberDownward:
         *p << _T("WARNING: Final camber (") << Sub2(_T("C"), _T("F")) << _T(") is downward. The girder may end up with a sag.");
         break;
      case SagWarning::ScreedCamberGreater:
         *p << _T("WARNING: Screed camber (C) is greater than the ") << data.sagCamberType << _T(" camber at time of deck casting, D. The girder may end up with a sag.");
         break;
      case SagWarning::ScreedCamberNearlyEqual:
         *p << _T("WARNING: Screed camber (C) is nearly equal to the ") << data.sagCamberType << _T(" camber at time of deck casting, D. The girder may end up with a sag.");
         break;
      }
      *p << color(Black) << rptNewLine;
   }

   if (data.bMightSagAtLowerBoundCamber)
   {
      p = new rptParagraph;
      *pChapter << p;
      *p << _T("Screed camber (C) is greater than the lower bound camber at time of deck casting (") << data.lowerBoundCamberFactor * 100 << _T("% of D") << Sub(data.minDays) << _T("). The girder may end up with a sag if the deck is placed at day ") << data.minDays << _T(" and the actual camber is a lower bound value.") << rptNewLine;
   }

   const auto strCamberTiming = data.GetCamberTimingMessage();
   if (!strCamberTiming.empty())
   {
      p = new rptParagraph;
      *pChapter << p;
      *p << _T("NOTE: ") << strCamberTiming << rptNewLine;
   }

   p = new rptParagraph(rptStyleManager::GetFootnoteStyle());
   *pChapter << p;
   *p << _T("* End Types to be determined by the Designer.") << rptNewLine;
   *p << _T("** Intermediate Diaphragm Type to be determined by the Designer.") << rptNewLine;
   *p << _T("*** ") << Sub2(_T("L"),_T("d")) << _T(" to be determined by the Designer.") << rptNewLine;

   if ( data.bIsSlab && data.debondResult == DEBOND_ERROR_SYMMETRIC )
   {
      *p << _T("% Debonding must be symmetric for this girder schedule.") << rptNewLine;
   }

   if ( !data.bCanReportPrestressInformation )
   {
      *p << _T("# Prestressing information could not be included in the girder schedule because strand input is not consistent with the standard WSDOT details.") << rptNewLine;
   }

   if ( familyCLSID == CLSID_WFBeamFamily || familyCLSID == CLSID_UBeamFamily )
   {
      *p << _T("## H1 is computed as the height of the girder H + 3\" + \"A\" Dimension. Designers shall check H1 for the effect of vertical curve and increase as necessary.") << rptNewLine;
   }

   if (data.stirrupResult < 0)
   {
      *p << _T("### ") << data.GetStirrupMessage() << rptNewLine;
   }

   if ( !data.bHasHaulTruck )
   {
      *p << _T("++ Shipping analysis not performed") << rptNewLine;
   }

   const auto topFlangeThicknesses = CGirderScheduleData::GetTopFlangeThicknesses(pBroker, segmentKey);
   if (!topFlangeThicknesses.empty())
   {
      INIT_UV_PROTOTYPE(rptLengthUnitValue, thickness, pDisplayUnits->GetComponentDimUnit(), true);

      rptRcTable* ptfTable = rptStyleManager::CreateDefaultTable(2, _T("Top Flange Thickness"));
      ptfTable->SetNumberOfHeaderRows(1);

      *p << rptNewLine << ptfTable;

      row = 0;
      (*ptfTable)(row, 0) << _T("Location");
      (*ptfTable)(row, 1) << _T("Thickness");

      row = ptfTable->GetNumberOfHeaderRows();
      for (const auto& tf : topFlangeThicknesses)
      {
         if (tf.IsBearing())
            (*ptfTable)(row, 0) << _T("CL Brg.");
         else
            (*ptfTable)(row, 0) << tf.GetLocation();

         for (std::size_t i = 0; i < tf.thickness.size(); i++)
         {
            if (1 < tf.thickness.size())
               (*ptfTable)(row, 1) << _T("Flange ") << (i + 1) << _T(": ");

            (*ptfTable)(row, 1) << thickness.SetValue(tf.thickness[i]);
         }

         row++;
      }
   }

   return pChapter;
}


