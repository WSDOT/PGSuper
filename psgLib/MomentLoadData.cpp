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
// MomentLoadData.cpp: implementation of the CMomentLoadData class.
//
//////////////////////////////////////////////////////////////////////

#include "StdAfx.h"
#include <System/CheckedRead.h>
#include <PsgLib\MomentLoadData.h>


CMomentLoadData::CMomentLoadData():
m_ID(INVALID_ID),
m_LoadCase(UserLoads::DC),
m_StageIndex(INVALID_INDEX),
m_Magnitude(0.0),
m_Location(0.5),
m_Fractional(true),
m_Description(_T(""))
{

}

bool CMomentLoadData::operator == (const CMomentLoadData& rOther) const
{
   if (m_StageIndex != rOther.m_StageIndex)
   {
      return false;
   }

   if (m_LoadCase != rOther.m_LoadCase)
   {
      return false;
   }

   if ( !m_SpanKey.IsEqual(rOther.m_SpanKey) )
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

bool CMomentLoadData::operator != (const CMomentLoadData& rOther) const
{
   return !(*this == rOther);
}


void CMomentLoadData::Save(WBFL::System::IStructuredSave* pSave)
{
   pSave->BeginUnit(_T("MomentLoad"),8.0); // changed for version 4 with PGSplice

   pSave->Property(_T("ID"), m_ID);

   pSave->Property(_T("LoadCase"), (long)m_LoadCase);

   // stopped storing this in version 8... we don't need it
   //pSave->Property(_T("EventID"), (long)m_EventID); // changed to event id in version 7
   //if ( FAILED(hr) )
   //{
   //   return;
   //}

   SpanIndexType spanIdx = m_SpanKey.spanIndex;
   GirderIndexType gdrIdx = m_SpanKey.girderIndex;

   pSave->Property(_T("Span"), spanIdx);

   pSave->Property(_T("Girder"), gdrIdx);
   
   pSave->Property(_T("Location"), m_Location);

   pSave->Property(_T("Magnitude"), m_Magnitude);

   pSave->Property(_T("Fractional"), (long)m_Fractional);

   pSave->Property(_T("Description"), m_Description.c_str());


   pSave->EndUnit();
}

void CMomentLoadData::Load(WBFL::System::IStructuredLoad* pLoad)
{

   WBFL::System::BeginRequiredUnit(pLoad, _T("MomentLoad"));

   Float64 version = pLoad->GetVersion();


   if ( 5.0 <= version )
   {
      m_ID = WBFL::System::Read<IDType>(pLoad, _T("ID"));
      UserLoads::ms_NextMomentLoadID = Max(UserLoads::ms_NextMomentLoadID,m_ID);
   }
   else
   {
      m_ID = UserLoads::ms_NextMomentLoadID++;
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
   else if ( version < 7 )
   {
      // we don't need this parameters, forget it
      m_StageIndex = WBFL::System::Read<IndexType>(pLoad, _T("EventIndex"));
   }
   else if ( version < 8 )
   {
      // stopped storing this in version 8
      // we don't need this parameter, forget it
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


   // NOTE: In pre Jan, 2011 versions, "all spans" and "all girders" were hardcoded to 10000, 
   // then we changed to the ALL_SPANS/ALL_GIRDERS constants
   // "all spans" and "all girders" were saved as 10000 up to version 6. In version 6
   // the ALL_SPANS and ALL_GIRDERS constants were saved
   SpanIndexType spanIdx = WBFL::System::Read<IndexType>(pLoad, _T("Span"));
   if ( version < 6 && 10000 == spanIdx )
   {
      spanIdx = ALL_SPANS;
   }

   GirderIndexType gdrIdx = WBFL::System::Read<IndexType>(pLoad, _T("Girder"));
   if ( version < 6 && 10000 == gdrIdx )
   {
      gdrIdx = ALL_GIRDERS;
   }

   m_SpanKey.spanIndex   = spanIdx;
   m_SpanKey.girderIndex  = gdrIdx;
   
   m_Location = WBFL::System::Read<Float64>(pLoad, _T("Location"));

   m_Magnitude = WBFL::System::Read<Float64>(pLoad, _T("Magnitude"));

   m_Fractional = WBFL::System::Read<Int32>(pLoad, _T("Fractional")) != 0;

   m_Description = WBFL::System::Read<std::_tstring>(pLoad, _T("Description"));

   pLoad->EndUnit();
}
