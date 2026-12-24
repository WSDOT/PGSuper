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

class IBridge;
class IEAFDisplayUnits;
class pgsHorizontalShearArtifact;

/*****************************************************************************
CLASS 
   CInterfaceShearDetails

   Encapsulates the construction of the horizontal interface shear check table.


DESCRIPTION
   Encapsulates the construction of the horizontal interface shear check table.

LOG
   rdp : 12.26.1998 : Created file
*****************************************************************************/

class REPORTINGCLASS CInterfaceShearDetails
{
public:
   //------------------------------------------------------------------------
   // Default constructor
   CInterfaceShearDetails(std::shared_ptr<IEAFDisplayUnits> pDisplayUnits);

   //------------------------------------------------------------------------
   // Destructor
   virtual ~CInterfaceShearDetails();

   //------------------------------------------------------------------------
   // Builds the table.
   void Build(std::shared_ptr<WBFL::EAF::Broker> pBroker, WBFL::Reporter::Chapter* pChapter, const CGirderKey& girderKey, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, IntervalIndexType intervalIdx, pgsTypes::LimitState ls);

protected:
   void BuildDesign(std::shared_ptr<WBFL::EAF::Broker> pBroker, WBFL::Reporter::Chapter* pChapter, const CGirderKey& girderKey, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, IntervalIndexType intervalIdx, pgsTypes::LimitState ls);
   void BuildRating(std::shared_ptr<WBFL::EAF::Broker> pBroker, WBFL::Reporter::Chapter* pChapter, const CGirderKey& girderKey, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, IntervalIndexType intervalIdx, pgsTypes::LimitState ls);

private:
   //------------------------------------------------------------------------
   // Copy constructor
   CInterfaceShearDetails(const CInterfaceShearDetails& rOther) = delete;

   DECLARE_UV_PROTOTYPE(rptPointOfInterest, location);
   DECLARE_UV_PROTOTYPE(WBFL::Reporter::ForceUnitValue, shear);
   DECLARE_UV_PROTOTYPE(WBFL::Reporter::ForcePerLengthUnitValue, shear_per_length);
   DECLARE_UV_PROTOTYPE(WBFL::Reporter::StressUnitValue, fy);
   DECLARE_UV_PROTOTYPE(WBFL::Reporter::StressUnitValue, stress);
   DECLARE_UV_PROTOTYPE(WBFL::Reporter::StressUnitValue, stress_with_tag);
   DECLARE_UV_PROTOTYPE(WBFL::Reporter::AreaPerLengthUnitValue, AvS);
   DECLARE_UV_PROTOTYPE(WBFL::Reporter::LengthUnitValue, dim);
   DECLARE_UV_PROTOTYPE(WBFL::Reporter::AreaUnitValue, area);
   DECLARE_UV_PROTOTYPE(WBFL::Reporter::Length3UnitValue, l3);
   DECLARE_UV_PROTOTYPE(WBFL::Reporter::Length4UnitValue, l4);

   bool m_bIsSpec2007orNewer;
   pgsTypes::ShearFlowMethod m_ShearFlowMethod;
   bool m_bDeckPanels;

   WBFL::Reporter::Table* CreateVuiTable(std::shared_ptr<WBFL::EAF::Broker> pBroker, WBFL::Reporter::Chapter* pChapter,const CGirderKey& girderKey,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits);
   void FillVuiTable(WBFL::Reporter::Table* pTable, RowIndexType row, const pgsPointOfInterest& poi, const pgsHorizontalShearArtifact* pArtifact);
   
   WBFL::Reporter::Table* CreateAvfTable(std::shared_ptr<WBFL::EAF::Broker> pBroker, WBFL::Reporter::Chapter* pChapter, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits);
   void FillAvfTable(WBFL::Reporter::Table* pTable, RowIndexType row, const pgsPointOfInterest& poi, const pgsHorizontalShearArtifact* pArtifact);
   
   WBFL::Reporter::Table* CreateVniTable(std::shared_ptr<WBFL::EAF::Broker> pBroker, WBFL::Reporter::Chapter* pChapter, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, const CGirderKey& girderKey,bool bIsUHPC, const std::vector<std::pair<SegmentIndexType, const pgsHorizontalShearArtifact*>>& vSegmentArtifacts, std::vector<std::pair<SegmentIndexType, const pgsHorizontalShearArtifact*>>& vClosureArtifacts);
   void FillVniTable(WBFL::Reporter::Table* pTable, RowIndexType row, const pgsPointOfInterest& poi, bool bIsUHPC, const pgsHorizontalShearArtifact* pArtifact);
   
   WBFL::Reporter::Table* CreateMinAvfTable(WBFL::Reporter::Chapter* pChapter, std::shared_ptr<IBridge> pBridge, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, bool bIsRoughened, bool doAllStirrupsEngageDeck,bool bIsUHPC);
   void FillMinAvfTable(WBFL::Reporter::Table* pTable, RowIndexType row, const pgsPointOfInterest& poi, const pgsHorizontalShearArtifact* pArtifact, Float64 llss, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits, bool bIsUHPC);
};
