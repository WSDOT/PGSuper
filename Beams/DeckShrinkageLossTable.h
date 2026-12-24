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

// ElasticGainDueToDeckShrinkageTable.h : Declaration of the CElasticGainDueToDeckShrinkageTable

#ifndef __ElasticGainDueToDeckShrinkageTABLE_H_
#define __ElasticGainDueToDeckShrinkageTABLE_H_

#include "resource.h"       // main symbols
#include <Details.h>
#include <EAF\EAFDisplayUnits.h>
#include <PgsExt\ReportCreepCoefficient.h>
#include <PgsExt/ReportPointOfInterest.h>

class WBFL::LRFD::Losses;
class CGirderData;

/////////////////////////////////////////////////////////////////////////////
// CElasticGainDueToDeckShrinkageTable
class CElasticGainDueToDeckShrinkageTable : public WBFL::Reporter::Table
{
public:
   static CElasticGainDueToDeckShrinkageTable* PrepareTable(WBFL::Reporter::Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level);
   void AddRow(WBFL::Reporter::Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,RowIndexType row,const LOSSDETAILS* pDetails,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level);

private:
   CElasticGainDueToDeckShrinkageTable(ColumnIndexType NumColumns, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits);

   DECLARE_UV_PROTOTYPE( rptPointOfInterest,  spanloc );
   DECLARE_UV_PROTOTYPE( rptPointOfInterest,  gdrloc );
   DECLARE_UV_PROTOTYPE( WBFL::Reporter::LengthUnitValue,  offset );
   DECLARE_UV_PROTOTYPE( WBFL::Reporter::StressUnitValue,  mod_e );
   DECLARE_UV_PROTOTYPE( WBFL::Reporter::ForceUnitValue,   force );
   DECLARE_UV_PROTOTYPE( WBFL::Reporter::AreaUnitValue,    area );
   DECLARE_UV_PROTOTYPE( WBFL::Reporter::Length4UnitValue, mom_inertia );
   DECLARE_UV_PROTOTYPE( WBFL::Reporter::Length3UnitValue, section_modulus );
   DECLARE_UV_PROTOTYPE( WBFL::Reporter::LengthUnitValue,  ecc );
   DECLARE_UV_PROTOTYPE( WBFL::Reporter::MomentUnitValue,  moment );
   DECLARE_UV_PROTOTYPE( WBFL::Reporter::StressUnitValue,  stress );
   DECLARE_UV_PROTOTYPE( WBFL::Reporter::TimeUnitValue,    time);
   WBFL::Reporter::Scalar scalar;
   WBFL::Reporter::Scalar strain;
   rptCreepCoefficient creep;

   IntervalIndexType compositeIntervalIdx;
   bool m_bIsUHPC;

   const CGirderData* m_pGD;
   Float64 m_Sign;
};

#endif //__ElasticGainDueToDeckShrinkageTABLE_H_
