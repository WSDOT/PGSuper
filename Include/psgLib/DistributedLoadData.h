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

#include <System/IStructuredLoad.h>
#include <System/IStructuredSave.h>
#include <System/ValidationReport.h>
#include "PsgLibLib.h"

#include <PsgLib\PointLoadData.h>  // for enums


class PSGLIBCLASS CDistributedLoadData  
{
public:
	CDistributedLoadData();
   CDistributedLoadData(const CDistributedLoadData& other) = default;
	virtual ~CDistributedLoadData() = default;

   CDistributedLoadData& operator=(const CDistributedLoadData& other) = default;

   void Save(WBFL::System::IStructuredSave* pSave);
   void Load(WBFL::System::IStructuredLoad* pSave);

   /// Adds the errors in the load to the report. The message has the field, and the caller adds where it is.
   void Validate(WBFL::System::ValidationReport& report) const;

   bool operator == (const CDistributedLoadData& rOther) const;
   bool operator != (const CDistributedLoadData& rOther) const;

   // properties
   IDType                         m_ID; // this is the load's ID
   UserLoads::LoadCase            m_LoadCase;
   UserLoads::DistributedLoadType m_Type;

   CSpanKey m_SpanKey;
   Float64  m_StartLocation; 
   Float64  m_EndLocation;  
   Float64  m_WStart;    // if load type is uniform, then locations are ignored and this is only 
   Float64  m_WEnd;
   bool     m_Fractional;
   std::_tstring m_Description;

   EventIndexType m_StageIndex; // this is the event index corresponding to the old stage model (BrideSite1,2,3)
};
