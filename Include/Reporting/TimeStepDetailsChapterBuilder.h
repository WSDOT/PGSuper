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

#pragma once

#include <Reporting\ReportingExp.h>
#include <Reporter\Chapter.h>
#include <Reporting\PGSuperChapterBuilder.h>

#include <IFace\AnalysisResults.h>

struct TIME_STEP_DETAILS;
class IIntervals;
class IMaterials;


class REPORTINGCLASS CTimeStepDetailsChapterBuilder : public CPGSuperChapterBuilder
{
public:
   CTimeStepDetailsChapterBuilder(bool bSelect = true);

   virtual LPCTSTR GetName() const override;
   virtual WBFL::Reporter::Chapter* Build(const std::shared_ptr<const WBFL::ReportMgr::ReportSpecification>& pRptSpec,Uint16 level) const override;

protected:
   WBFL::Reporter::Table* BuildIntervalTable(const TIME_STEP_DETAILS& tsDetails,std::shared_ptr<IIntervals> pIntervals,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildConcreteTable(const TIME_STEP_DETAILS& tsDetails, const CSegmentKey& segmentKey, std::shared_ptr<IMaterials> pMaterials, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildComponentPropertiesTable(const TIME_STEP_DETAILS& tsDetails, bool bHasDeck, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildSectionPropertiesTable(const TIME_STEP_DETAILS& tsDetails, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildFreeCreepDeformationTable(const TIME_STEP_DETAILS& tsDetails, bool bHasDeck, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildStrandRelaxationTable(const TIME_STEP_DETAILS& tsDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildSegmentTendonRelaxationTable(const TIME_STEP_DETAILS& tsDetails, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildGirderTendonRelaxationTable(const TIME_STEP_DETAILS& tsDetails, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildComponentRestrainingForceTable(const TIME_STEP_DETAILS& tsDetails, bool bHasDeck, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildSectionRestrainingForceTable(const TIME_STEP_DETAILS& tsDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildSectionRestrainingDeformationTable(const TIME_STEP_DETAILS& tsDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildRestrainedSectionForceTable(const TIME_STEP_DETAILS& tsDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildRestrainedComponentForceTable(const TIME_STEP_DETAILS& tsDetails,bool bHasDeck, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildIncrementalForceTable(std::shared_ptr<WBFL::EAF::Broker> pBroker,const std::vector<pgsTypes::ProductForceType>& vLoads,const TIME_STEP_DETAILS& tsDetails, bool bHasDeck, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildIncrementalStressTable(std::shared_ptr<WBFL::EAF::Broker> pBroker,const std::vector<pgsTypes::ProductForceType>& vLoads,const TIME_STEP_DETAILS& tsDetails, bool bHasDeck, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildIncrementalStrainTable(std::shared_ptr<WBFL::EAF::Broker> pBroker, const std::vector<pgsTypes::ProductForceType>& vLoads, const TIME_STEP_DETAILS& tsDetails, bool bHasDeck, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   WBFL::Reporter::Table* BuildConcreteStressSummaryTable(std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,ResultsType resultsType,bool bGirder,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;

   void ReportCreepDetails(WBFL::Reporter::Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,IntervalIndexType firstIntervalIdx,IntervalIndexType lastIntervalIdx,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportShrinkageDetails(WBFL::Reporter::Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,IntervalIndexType firstIntervalIdx,IntervalIndexType lastIntervalIdx,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportStrandRelaxationDetails(WBFL::Reporter::Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,IntervalIndexType firstIntervalIdx,IntervalIndexType lastIntervalIdx,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportSegmentTendonRelaxationDetails(WBFL::Reporter::Chapter* pChapter, std::shared_ptr<WBFL::EAF::Broker> pBroker, const pgsPointOfInterest& poi, IntervalIndexType firstIntervalIdx, IntervalIndexType lastIntervalIdx, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
   void ReportGirderTendonRelaxationDetails(WBFL::Reporter::Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,IntervalIndexType firstIntervalIdx,IntervalIndexType lastIntervalIdx,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const;
};
