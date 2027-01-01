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
// PointLoadData.cpp: implementation of the CPointLoadData class.
//
//////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include <System/CheckedRead.h>
#include <System/InputRules.h>
#include <PsgLib\PointLoadData.h>


IDType UserLoads::ms_NextDistributedLoadID = 0;
IDType UserLoads::ms_NextPointLoadID = 10000;
IDType UserLoads::ms_NextMomentLoadID = 20000;

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CPointLoadData::CPointLoadData():
m_ID(INVALID_ID),
m_LoadCase(UserLoads::DC),
m_StageIndex(INVALID_INDEX),
m_SpanKey(0,0),
m_Magnitude(0.0),
m_Location(0.5),
m_Fractional(true),
m_Description(_T(""))
{
   m_bLoadOnCantilever[pgsTypes::metStart] = false;
   m_bLoadOnCantilever[pgsTypes::metEnd]   = false;
}

void CPointLoadData::Validate(WBFL::System::ValidationReport& report) const
{
   using namespace WBFL::System;
   RequireNumber(report, m_Magnitude, _T("PGS.Load.Magnitude"), _T("The magnitude of the load"));
   RequireZeroOrMore(report, m_Location, _T("PGS.Load.Location"), _T("The location of the load"));
   if (m_Fractional && !::IsLE(m_Location, 1.0))
   {
      report.AddError(_T("PGS.Load.FractionalLocation"), _T("A location that is a fraction of the span can't be more than 1."), { {_T("location"), m_Location} });
   }
}

bool CPointLoadData::operator == (const CPointLoadData& rOther) const
{
   if (m_StageIndex != rOther.m_StageIndex)
   {
      return false;
   }

   if (m_LoadCase != rOther.m_LoadCase)
   {
      return false;
   }

   if (!m_SpanKey.IsEqual(rOther.m_SpanKey))
   {
      return false;
   }

   if ( m_bLoadOnCantilever[pgsTypes::metStart] != rOther.m_bLoadOnCantilever[pgsTypes::metStart] )
   {
      return false;
   }

   if ( m_bLoadOnCantilever[pgsTypes::metEnd] != rOther.m_bLoadOnCantilever[pgsTypes::metEnd] )
   {
      return false;
   }

   if (m_Location != rOther.m_Location)
   {
      return false;
   }

   if (m_Fractional != rOther.m_Fractional)
   {
      return false;
   }

   if (m_Magnitude != rOther.m_Magnitude)
   {
      return false;
   }

   if (m_Description != rOther.m_Description)
   {
      return false;
   }

   return true;
}

bool CPointLoadData::operator != (const CPointLoadData& rOther) const
{
   return !(*this == rOther);
}


void CPointLoadData::Save(WBFL::System::IStructuredSave* pSave)
{
   pSave->BeginUnit(_T("PointLoad"),8.0);

   pSave->Property(_T("ID"), m_ID);

   pSave->Property(_T("LoadCase"), (long)m_LoadCase);

   // stopped storing this with version 8
   // we don't need to store the event ID... the timeline manager stores our load ID with an event
   //pSave->Property(_T("EventID"), (long)m_EventID); // storing ID starting with version 7
   //if ( FAILED(hr) )
   //{
   //   return;
   //}

   // In pre Jan, 2011 versions, "all spans" and "all girders" were hardcoded to 10000, then we changed to the ALL_SPANS/ALL_GIRDERS value
   // Keep backward compatibility by saving the 10k value
   SpanIndexType spanIdx  = (m_SpanKey.spanIndex   == ALL_SPANS   ? 10000 : m_SpanKey.spanIndex);
   GirderIndexType gdrIdx = (m_SpanKey.girderIndex == ALL_GIRDERS ? 10000 : m_SpanKey.girderIndex);

   pSave->Property(_T("Span"), spanIdx);

   pSave->Property(_T("Girder"), gdrIdx);

   // added in version 6
   pSave->Property(_T("LoadOnStartCantilever"), m_bLoadOnCantilever[pgsTypes::metStart]);

   pSave->Property(_T("LoadOnEndCantilever"), m_bLoadOnCantilever[pgsTypes::metEnd]);
   
   pSave->Property(_T("Location"), m_Location);

   pSave->Property(_T("Magnitude"), m_Magnitude);

   pSave->Property(_T("Fractional"), (long)m_Fractional);

   pSave->Property(_T("Description"), m_Description.c_str());


   pSave->EndUnit();
}

void CPointLoadData::Load(WBFL::System::IStructuredLoad* pLoad)
{

   WBFL::System::BeginRequiredUnit(pLoad, _T("PointLoad"));

   Float64 version = pLoad->GetVersion();


   if ( 5.0 <= version )
   {
      m_ID = WBFL::System::Read<IDType>(pLoad, _T("ID"));
      UserLoads::ms_NextPointLoadID = Max(UserLoads::ms_NextPointLoadID,m_ID);
   }
   else
   {
      m_ID = UserLoads::ms_NextPointLoadID++;
   }

   const auto loadCaseValue = WBFL::System::Read<Int32>(pLoad, _T("LoadCase"));

   if (loadCaseValue == UserLoads::DC)
   {
      m_LoadCase = UserLoads::DC;
   }
   else if(loadCaseValue == UserLoads::DW)
   {
      m_LoadCase = UserLoads::DW;
   }
   else if(loadCaseValue == UserLoads::LL_IM)
   {
      m_LoadCase = UserLoads::LL_IM;
   }
   else
   {
      ATLASSERT(false);
      THROW_LOAD(InvalidFileFormat,pLoad);
   }

   if ( version < 4 )
   {
      m_StageIndex = WBFL::System::Read<IndexType>(pLoad, _T("Stage"));
   }
   else if ( version < 7 )
   {
      // we didn't need to store the event index... just load it and forget it
      m_StageIndex = WBFL::System::Read<IndexType>(pLoad, _T("EventIndex"));
   }
   else if ( version < 8 )
   {
      // starting with version 8, we don't store the event ID
      // prior to version 8, we stored it, but don't need it
      // just load the event id and forget about it
      (void)WBFL::System::Read<IDType>(pLoad, _T("EventID"));
      //m_EventID = VARIANT2ID(var);
   }


   // prior to version 3, stages were 0=BridgeSite1, 1=BridgeSite2, 2=BridgeSite3
   // Version 3 and later, stages are pgsTypes::BridgeSite1, pgsTypes::BridgeSite2, pgsTypes::BridgeSite3
   // adjust the stage value here
   if ( version < 3 )
   {
      switch(m_StageIndex)
      {
         // when the generalized stage model was created (PGSplice) the BridgeSiteX constants where removed
         // use the equivalent value
      case 0: m_StageIndex = 2;/*pgsTypes::BridgeSite1;*/ break;
      case 1: m_StageIndex = 3;/*pgsTypes::BridgeSite2;*/ break;
      case 2: m_StageIndex = 4;/*pgsTypes::BridgeSite3;*/ break;
      default:
         ATLASSERT(false);
      }
   }

   // see note in Save method about span/girder == 10000
   m_SpanKey.spanIndex = WBFL::System::Read<IndexType>(pLoad, _T("Span"));
   if ( 10000 == m_SpanKey.spanIndex)
   {
      m_SpanKey.spanIndex = ALL_SPANS;
   }

   m_SpanKey.girderIndex = WBFL::System::Read<IndexType>(pLoad, _T("Girder"));
   if ( 10000 == m_SpanKey.girderIndex )
   {
      m_SpanKey.girderIndex = ALL_GIRDERS;
   }

   if ( 6 <= version )
   {
      m_bLoadOnCantilever[pgsTypes::metStart] = WBFL::System::Read<Int32>(pLoad, _T("LoadOnStartCantilever")) != 0;

      m_bLoadOnCantilever[pgsTypes::metEnd] = WBFL::System::Read<Int32>(pLoad, _T("LoadOnEndCantilever")) != 0;
   }
   
   m_Location = WBFL::System::Read<Float64>(pLoad, _T("Location"));

   m_Magnitude = WBFL::System::Read<Float64>(pLoad, _T("Magnitude"));

   m_Fractional = WBFL::System::Read<Int32>(pLoad, _T("Fractional")) != 0;

   if ( 1 < version )
   {
      m_Description = WBFL::System::Read<std::_tstring>(pLoad, _T("Description"));
   }

   pLoad->EndUnit();
}
