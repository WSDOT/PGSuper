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
// DistributedLoadData.cpp: implementation of the CDistributedLoadData class.
//
//////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include <System/CheckedRead.h>
#include <System/InputRules.h>
#include <PsgLib\DistributedLoadData.h>

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CDistributedLoadData::CDistributedLoadData():
m_ID(INVALID_ID),
m_LoadCase(UserLoads::DC),
m_StageIndex(INVALID_INDEX),
m_Type(UserLoads::Trapezoidal),
m_WStart(0.0),
m_WEnd(0.0),
m_StartLocation(0.25),
m_EndLocation(0.75),
m_Fractional(true),
m_Description(_T(""))
{

}

void CDistributedLoadData::Validate(WBFL::System::ValidationReport& report) const
{
   using namespace WBFL::System;
   RequireNumber(report, m_WStart, _T("PGS.Load.Magnitude"), _T("The magnitude of the load"));
   if (m_Type == UserLoads::Uniform) return; // it is on the entire span, and the other values aren't used

   RequireNumber(report, m_WEnd, _T("PGS.Load.Magnitude"), _T("The magnitude of the load"));
   RequireZeroOrMore(report, m_StartLocation, _T("PGS.Load.Location"), _T("The start of the load"));
   const ContextFields context{ {_T("start"), m_StartLocation}, {_T("end"), m_EndLocation} };
   if (!(m_StartLocation < m_EndLocation))
   {
      report.AddError(_T("PGS.Load.StartBeforeEnd"), _T("The start of the load must be before its end."), context);
   }
   if (m_Fractional && !::IsLE(m_EndLocation, 1.0))
   {
      report.AddError(_T("PGS.Load.FractionalLocation"), _T("A location that is a fraction of the span can't be more than 1."), context);
   }
}

bool CDistributedLoadData::operator == (const CDistributedLoadData& rOther) const
{
   if (m_StageIndex != rOther.m_StageIndex)
      return false;

   if (m_LoadCase != rOther.m_LoadCase)
      return false;

   if ( !m_SpanKey.IsEqual(rOther.m_SpanKey) )
      return false;

   if (m_Type != rOther.m_Type)
      return false;

   if (m_StartLocation != rOther.m_StartLocation)
      return false;

   if (m_EndLocation != rOther.m_EndLocation)
      return false;

   if (m_Fractional != rOther.m_Fractional)
      return false;

   if (m_WStart != rOther.m_WStart)
      return false;

   if (m_WEnd != rOther.m_WEnd)
      return false;

   if (m_Description != rOther.m_Description)
      return false;

   return true;
}

bool CDistributedLoadData::operator != (const CDistributedLoadData& rOther) const
{
   return !(*this == rOther);
}


void CDistributedLoadData::Save(WBFL::System::IStructuredSave* pSave)
{
   pSave->BeginUnit(_T("DistributedLoad"),7.0); // changed for version 4 with PGSplice

   pSave->Property(_T("ID"), m_ID);

   pSave->Property(_T("LoadCase"), (long)m_LoadCase);

   // stopped storing this in version 7... we don't need it
   //pSave->Property(_T("EventID"), (long)m_EventID); // changed to event ID in version 6
   //if ( FAILED(hr) )
   //   return;

   pSave->Property(_T("Type"), (long)m_Type);

   SpanIndexType spanIdx  = m_SpanKey.spanIndex;
   GirderIndexType gdrIdx = m_SpanKey.girderIndex;

   // In pre Jan, 2011 versions, all spans and all girders were hardcoded to 10000, then we changed to the ALL_SPANS/ALL_GIRDERS value
   // Keep backward compatibility by saving the 10k value
   spanIdx = (spanIdx == ALL_SPANS   ? 10000 : spanIdx);
   gdrIdx  = (gdrIdx  == ALL_GIRDERS ? 10000 : gdrIdx);

   pSave->Property(_T("Span"), spanIdx);

   pSave->Property(_T("Girder"), gdrIdx);
   
   pSave->Property(_T("StartLocation"), m_StartLocation);

   pSave->Property(_T("EndLocation"), m_EndLocation);

   pSave->Property(_T("WStart"), m_WStart);

   pSave->Property(_T("WEnd"), m_WEnd);

   pSave->Property(_T("Fractional"), (long)m_Fractional);

   pSave->Property(_T("Description"), m_Description.c_str());

   pSave->EndUnit();
}

void CDistributedLoadData::Load(WBFL::System::IStructuredLoad* pLoad)
{

   WBFL::System::BeginRequiredUnit(pLoad, _T("DistributedLoad"));

   Float64 version = pLoad->GetVersion();

   if ( 5.0 <= version )
   {
      m_ID = WBFL::System::Read<IDType>(pLoad, _T("ID"));
      UserLoads::ms_NextDistributedLoadID = Max(UserLoads::ms_NextDistributedLoadID,m_ID);
   }
   else
   {
      m_ID = UserLoads::ms_NextDistributedLoadID++;
   }

   const auto loadCaseValue = WBFL::System::Read<Int32>(pLoad, _T("LoadCase"));

   if (loadCaseValue==UserLoads::DC)
   {
      m_LoadCase = UserLoads::DC;
   }
   else if(loadCaseValue==UserLoads::DW)
   {
      m_LoadCase = UserLoads::DW;
   }
   else if(loadCaseValue==UserLoads::LL_IM)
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
   else if ( version < 6 )
   {
      // we don't need this parameter, just forget about it
      m_StageIndex = WBFL::System::Read<IndexType>(pLoad, _T("EventIndex"));
   }
   else if ( version < 7 )
   {
      // stopped storing this in version 7
      // we don't need this parameter, just forget about it
      (void)WBFL::System::Read<IDType>(pLoad, _T("EventID"));
      //m_EventID = VARIANT2INDEX(var);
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

   const auto typeValue = WBFL::System::Read<Int32>(pLoad, _T("Type"));

   if (typeValue==UserLoads::Uniform)
   {
      m_Type = UserLoads::Uniform;
   }
   else if (typeValue==UserLoads::Trapezoidal)
   {
      m_Type = UserLoads::Trapezoidal;
   }
   else
   {
      ATLASSERT(false);
      THROW_LOAD(InvalidFileFormat,pLoad);
   }

   SpanIndexType spanIdx;
   GirderIndexType gdrIdx;

   spanIdx = WBFL::System::Read<IndexType>(pLoad, _T("Span"));
   if ( 10000 == spanIdx )
      spanIdx = ALL_SPANS;

   gdrIdx = WBFL::System::Read<IndexType>(pLoad, _T("Girder"));
   if ( 10000 == gdrIdx )
      gdrIdx = ALL_GIRDERS;

   m_SpanKey.spanIndex   = spanIdx;
   m_SpanKey.girderIndex = gdrIdx;
   
   m_StartLocation = WBFL::System::Read<Float64>(pLoad, _T("StartLocation"));

   m_EndLocation = WBFL::System::Read<Float64>(pLoad, _T("EndLocation"));

   m_WStart = WBFL::System::Read<Float64>(pLoad, _T("WStart"));

   m_WEnd = WBFL::System::Read<Float64>(pLoad, _T("WEnd"));

   m_Fractional = WBFL::System::Read<Int32>(pLoad, _T("Fractional")) != 0;

   if ( 1 < version )
   {
      m_Description = WBFL::System::Read<std::_tstring>(pLoad, _T("Description"));
   }

   pLoad->EndUnit();
}
