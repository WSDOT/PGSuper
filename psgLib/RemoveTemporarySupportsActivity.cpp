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
#include <System/CheckedRead.h>
#include <PsgLib\RemoveTemporarySupportsActivity.h>


CTemporarySupportActivityBase::CTemporarySupportActivityBase()
{
   m_bEnabled = false;
}

CTemporarySupportActivityBase::CTemporarySupportActivityBase(const CTemporarySupportActivityBase& rOther)
{
   MakeCopy(rOther);
}

CTemporarySupportActivityBase::~CTemporarySupportActivityBase()
{
}

CTemporarySupportActivityBase& CTemporarySupportActivityBase::operator= (const CTemporarySupportActivityBase& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

bool CTemporarySupportActivityBase::operator==(const CTemporarySupportActivityBase& rOther) const
{
   if ( m_bEnabled != rOther.m_bEnabled )
   {
      return false;
   }

   if ( m_TempSupports != rOther.m_TempSupports )
   {
      return false;
   }

   return true;
}

bool CTemporarySupportActivityBase::operator!=(const CTemporarySupportActivityBase& rOther) const
{
   return !operator==(rOther);
}

void CTemporarySupportActivityBase::Enable(bool bEnable)
{
   m_bEnabled = bEnable;
}

bool CTemporarySupportActivityBase::IsEnabled() const
{
   return m_bEnabled;
}

void CTemporarySupportActivityBase::Clear()
{
   m_TempSupports.clear();
}

void CTemporarySupportActivityBase::AddTempSupport(SupportIDType tsID)
{
   m_TempSupports.push_back(tsID);
   std::sort(m_TempSupports.begin(),m_TempSupports.end());
   m_bEnabled = true;
}

void CTemporarySupportActivityBase::AddTempSupports(const std::vector<SupportIDType>& tempSupports)
{
   m_TempSupports.insert(m_TempSupports.end(),tempSupports.begin(),tempSupports.end());
   std::sort(m_TempSupports.begin(),m_TempSupports.end());
   m_bEnabled = true;
}

const std::vector<SupportIDType>& CTemporarySupportActivityBase::GetTempSupports() const
{
   return m_TempSupports;
}

bool CTemporarySupportActivityBase::HasTempSupport(SupportIDType tsID) const
{
   std::vector<SupportIDType>::const_iterator found( std::find(m_TempSupports.begin(),m_TempSupports.end(),tsID) );
   return ( found != m_TempSupports.end() );
}

void CTemporarySupportActivityBase::RemoveTempSupport(SupportIDType tsID)
{
   std::vector<SupportIDType>::iterator found( std::find(m_TempSupports.begin(),m_TempSupports.end(),tsID) );
   if ( found != m_TempSupports.end() )
   {
      m_TempSupports.erase(found);
   }

   if ( m_TempSupports.size() == 0 )
   {
      m_bEnabled = false;
   }
}

IndexType CTemporarySupportActivityBase::GetTempSupportCount() const
{
   return m_TempSupports.size();
}

void CTemporarySupportActivityBase::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, GetUnitName());

   m_bEnabled = WBFL::System::Read<bool>(pStrLoad, _T("Enabled"));

   if ( m_bEnabled )
   {
      SupportIndexType N = WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount);
      for ( SupportIndexType i = 0; i < N; i++ )
      {
         m_TempSupports.push_back(WBFL::System::Read<IDType>(pStrLoad, _T("TempSupportID")));
      }
   }

   pStrLoad->EndUnit();
}

void CTemporarySupportActivityBase::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(GetUnitName(),1.0);
   pStrSave->Property(_T("Enabled"), m_bEnabled);

   if ( m_bEnabled )
   {
      pStrSave->Property(_T("Count"), m_TempSupports.size());

      std::vector<SupportIDType>::iterator tsIter(m_TempSupports.begin());
      std::vector<SupportIDType>::iterator tsIterEnd(m_TempSupports.end());
      for ( ; tsIter != tsIterEnd; tsIter++ )
      {
         pStrSave->Property(_T("TempSupportID"), *tsIter);
      }
   }

   pStrSave->EndUnit();
}

void CTemporarySupportActivityBase::MakeCopy(const CTemporarySupportActivityBase& rOther)
{
   m_bEnabled     = rOther.m_bEnabled;
   m_TempSupports = rOther.m_TempSupports;
}

void CTemporarySupportActivityBase::MakeAssignment(const CTemporarySupportActivityBase& rOther)
{
   MakeCopy(rOther);
}
