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
#include <PsgLib\ApplyLoadActivity.h>

CApplyLoadActivity::CApplyLoadActivity()
{
   m_bEnabled = false;
   m_bApplyIntermediateDiaphragmLoad = false;
   m_bApplyRailingSystemLoad = false;
   m_bApplyOverlayLoad = false;
   m_bApplyLiveLoad = false;
   m_bApplyRatingLiveLoad = false;
}

CApplyLoadActivity::CApplyLoadActivity(const CApplyLoadActivity& rOther)
{
   MakeCopy(rOther);
}

CApplyLoadActivity::~CApplyLoadActivity()
{
}

CApplyLoadActivity& CApplyLoadActivity::operator= (const CApplyLoadActivity& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

bool CApplyLoadActivity::operator==(const CApplyLoadActivity& rOther) const
{
   if ( m_bEnabled != rOther.m_bEnabled )
   {
      return false;
   }

   if (m_bApplyIntermediateDiaphragmLoad != rOther.m_bApplyIntermediateDiaphragmLoad)
   {
      return false;
   }

   if ( m_bApplyRailingSystemLoad != rOther.m_bApplyRailingSystemLoad )
   {
      return false;
   }

   if ( m_bApplyOverlayLoad != rOther.m_bApplyOverlayLoad )
   {
      return false;
   }

   if ( m_bApplyLiveLoad != rOther.m_bApplyLiveLoad )
   {
      return false;
   }

   if ( m_bApplyRatingLiveLoad != rOther.m_bApplyRatingLiveLoad )
   {
      return false;
   }

   if ( m_UserLoads != rOther.m_UserLoads )
   {
      return false;
   }

   return true;
}

bool CApplyLoadActivity::operator!=(const CApplyLoadActivity& rOther) const
{
   return !operator==(rOther);
}

void CApplyLoadActivity::Enable(bool bEnable)
{
   m_bEnabled = bEnable;
}

bool CApplyLoadActivity::IsEnabled() const
{
   return m_bEnabled;
}

void CApplyLoadActivity::Clear()
{
   m_bApplyRailingSystemLoad = false;
   m_bApplyIntermediateDiaphragmLoad = false;
   m_bApplyOverlayLoad       = false;
   m_bApplyLiveLoad          = false;
   m_bApplyRatingLiveLoad    = false;
   m_UserLoads.clear();
   m_bEnabled                = false;
}

void CApplyLoadActivity::ApplyIntermediateDiaphragmLoad(bool bApplyLoad)
{
   m_bApplyIntermediateDiaphragmLoad = bApplyLoad;
   Update();
}

bool CApplyLoadActivity::IsIntermediateDiaphragmLoadApplied() const
{
   return m_bApplyIntermediateDiaphragmLoad;
}

void CApplyLoadActivity::ApplyRailingSystemLoad(bool bApplyLoad)
{
   m_bApplyRailingSystemLoad = bApplyLoad;
   Update();
}

bool CApplyLoadActivity::IsRailingSystemLoadApplied() const
{
   return m_bApplyRailingSystemLoad;
}

void CApplyLoadActivity::ApplyOverlayLoad(bool bApplyLoad)
{
   m_bApplyOverlayLoad = bApplyLoad;
   Update();
}

bool CApplyLoadActivity::IsOverlayLoadApplied() const
{
   return m_bApplyOverlayLoad;
}

void CApplyLoadActivity::ApplyLiveLoad(bool bApplyLoad)
{
   m_bApplyLiveLoad = bApplyLoad;
   Update();
}

bool CApplyLoadActivity::IsLiveLoadApplied() const
{
   return m_bApplyLiveLoad;
}

void CApplyLoadActivity::ApplyRatingLiveLoad(bool bApplyLoad)
{
   m_bApplyRatingLiveLoad = bApplyLoad;
   Update();
}

bool CApplyLoadActivity::IsRatingLiveLoadApplied() const
{
   return m_bApplyRatingLiveLoad;
}

void CApplyLoadActivity::AddUserLoad(LoadIDType loadID)
{
   m_UserLoads.insert(loadID);
   Update();
}

void CApplyLoadActivity::RemoveUserLoad(LoadIDType loadID)
{
   std::set<LoadIDType>::iterator found = m_UserLoads.find(loadID);
   if ( found != m_UserLoads.end() )
   {
      m_UserLoads.erase(found);
   }
   Update();
}

bool CApplyLoadActivity::HasUserLoad(LoadIDType loadID) const
{
   std::set<LoadIDType>::const_iterator found = m_UserLoads.find(loadID);
   return found == m_UserLoads.end() ? false : true;
}

IndexType CApplyLoadActivity::GetUserLoadCount() const
{
   return m_UserLoads.size();
}

LoadIDType CApplyLoadActivity::GetUserLoadID(IndexType idx) const
{
   std::set<LoadIDType>::const_iterator iter(m_UserLoads.begin());
   for (IndexType i = 0; i < idx; i++)
   {
      iter++;
   }

   LoadIDType id = *iter;
   return id;
}

const std::set<LoadIDType>& CApplyLoadActivity::GetUserLoads() const
{
   return m_UserLoads;
}

void CApplyLoadActivity::SetUserLoads(const std::set<LoadIDType>& loads)
{
   m_UserLoads = loads;
   Update();
}

bool CApplyLoadActivity::IsUserLoadApplied() const
{
   return (0 < GetUserLoadCount() ? true : false);
}

void CApplyLoadActivity::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("ApplyLoad"));

   Float64 version = pStrLoad->GetVersion();

   m_bEnabled = WBFL::System::Read<bool>(pStrLoad, _T("Enabled"));

   if ( m_bEnabled )
   {
      if (2 < version )
      {
         // added in version 3
         m_bApplyIntermediateDiaphragmLoad = WBFL::System::Read<bool>(pStrLoad, _T("ApplyIntermediateDiaphragmLoad"));
      }

      m_bApplyRailingSystemLoad = WBFL::System::Read<bool>(pStrLoad, _T("ApplyRailingSystemLoad"));

      m_bApplyOverlayLoad = WBFL::System::Read<bool>(pStrLoad, _T("ApplyOverlayLoad"));

      m_bApplyLiveLoad = WBFL::System::Read<bool>(pStrLoad, _T("ApplyLiveLoad"));

      if ( 1 < version )
      {
         m_bApplyRatingLiveLoad = WBFL::System::Read<bool>(pStrLoad, _T("ApplyRatingLiveLoad"));
      }

      pStrLoad->BeginUnit(_T("UserLoads"));
      IndexType nLoads = WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount);
      for ( IndexType idx = 0; idx < nLoads; idx++ )
      {
         m_UserLoads.insert( WBFL::System::Read<IDType>(pStrLoad, _T("ID")) );
      }
      pStrLoad->EndUnit();
   }

   pStrLoad->EndUnit();
}

void CApplyLoadActivity::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("ApplyLoad"),3.0);
   pStrSave->Property(_T("Enabled"), m_bEnabled);

   if ( m_bEnabled )
   {
      pStrSave->Property(_T("ApplyIntermediateDiaphragmLoad"), m_bApplyIntermediateDiaphragmLoad); // added in verion 3
      pStrSave->Property(_T("ApplyRailingSystemLoad"), m_bApplyRailingSystemLoad);
      pStrSave->Property(_T("ApplyOverlayLoad"), m_bApplyOverlayLoad);
      pStrSave->Property(_T("ApplyLiveLoad"), m_bApplyLiveLoad);
      pStrSave->Property(_T("ApplyRatingLiveLoad"), m_bApplyRatingLiveLoad);

      pStrSave->BeginUnit(_T("UserLoads"),1.0);
      pStrSave->Property(_T("Count"), m_UserLoads.size());
      std::set<IDType>::iterator iter(m_UserLoads.begin());
      std::set<IDType>::iterator end(m_UserLoads.end());
      for ( ; iter != end; iter++ )
      {
         pStrSave->Property(_T("ID"), *iter);
      }
      pStrSave->EndUnit();
   }

   pStrSave->EndUnit();
}

void CApplyLoadActivity::MakeCopy(const CApplyLoadActivity& rOther)
{
   m_bEnabled                = rOther.m_bEnabled;
   m_bApplyIntermediateDiaphragmLoad = rOther.m_bApplyIntermediateDiaphragmLoad;
   m_bApplyRailingSystemLoad = rOther.m_bApplyRailingSystemLoad;
   m_bApplyOverlayLoad       = rOther.m_bApplyOverlayLoad;
   m_bApplyLiveLoad          = rOther.m_bApplyLiveLoad;
   m_bApplyRatingLiveLoad    = rOther.m_bApplyRatingLiveLoad;
   m_UserLoads               = rOther.m_UserLoads;
}

void CApplyLoadActivity::MakeAssignment(const CApplyLoadActivity& rOther)
{
   MakeCopy(rOther);
}

void CApplyLoadActivity::Update()
{
   // if none of the loads are applied... disable this activity
   if ( !m_bApplyIntermediateDiaphragmLoad && !m_bApplyRailingSystemLoad && !m_bApplyOverlayLoad && !m_bApplyLiveLoad && !m_bApplyRatingLiveLoad && m_UserLoads.size() == 0 )
   {
      m_bEnabled = false;
   }
   else
   {
      m_bEnabled = true;
   }
}
