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

// EffectivePrestressForceTable.h : Declaration of the CEffectivePrestressForceTable

#pragma once

#include "resource.h"       // main symbols
#include <Details.h>
#include <EAF\EAFDisplayUnits.h>


class WBFL::LRFD::Losses;
class CGirderData;

/////////////////////////////////////////////////////////////////////////////
// CEffectivePrestressForceTable
class CEffectivePrestressForceTable : public WBFL::Reporter::Table
{
public:
	static CEffectivePrestressForceTable* PrepareTable(WBFL::Reporter::Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const CSegmentKey& segmentKey,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level);
	void AddRow(WBFL::Reporter::Chapter* pChapter,std::shared_ptr<WBFL::EAF::Broker> pBroker,const pgsPointOfInterest& poi,RowIndexType row,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits,Uint16 level);

private:
   CEffectivePrestressForceTable(ColumnIndexType NumColumns, std::shared_ptr<IEAFDisplayUnits> pDisplayUnits);

   DECLARE_UV_PROTOTYPE( WBFL::Reporter::ForceUnitValue,   force );
   DECLARE_UV_PROTOTYPE( WBFL::Reporter::AreaUnitValue,    area );
   DECLARE_UV_PROTOTYPE( WBFL::Reporter::StressUnitValue,  stress);
   WBFL::Reporter::Scalar scalar;

   IntervalIndexType m_LiveLoadIntervalIdx;
};
