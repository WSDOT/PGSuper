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
#include <PsgLib\ErectPiersActivity.h>
#include <PsgLib\BridgeDescription2.h>
#include <PsgLib\PierData2.h>
#include <PsgLib\ClosureJointData.h>

CSupportActivityBase::CSupportActivityBase()
{
   m_bEnabled = false;
   m_bUpdateClosureKeys = true;
}

CSupportActivityBase::CSupportActivityBase(const CSupportActivityBase& rOther)
{
   m_bUpdateClosureKeys = true;
   MakeCopy(rOther);
}

CSupportActivityBase::~CSupportActivityBase()
{
}

CSupportActivityBase& CSupportActivityBase::operator= (const CSupportActivityBase& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

bool CSupportActivityBase::operator==(const CSupportActivityBase& rOther) const
{
   if ( m_bEnabled != rOther.m_bEnabled )
   {
      return false;
   }

   if (m_Piers != rOther.m_Piers )
   {
      return false;
   }

   if ( m_TempSupports != rOther.m_TempSupports )
   {
      return false;
   }

   return true;
}

bool CSupportActivityBase::operator!=(const CSupportActivityBase& rOther) const
{
   return !operator==(rOther);
}

void CSupportActivityBase::Enable(bool bEnable)
{
   m_bEnabled = bEnable;
}

bool CSupportActivityBase::IsEnabled() const
{
   return m_bEnabled;
}

void CSupportActivityBase::Clear()
{
   m_Piers.clear();
   m_TempSupports.clear();
   m_vClosureKeys.clear();
   m_bEnabled = false;
   m_bUpdateClosureKeys = true;
}

void CSupportActivityBase::AddPier(PierIDType pierID)
{
   m_Piers.insert(pierID);
   m_bEnabled = true;
   m_bUpdateClosureKeys = true;
}

void CSupportActivityBase::AddPiers(const std::vector<PierIDType>& piers)
{
   m_Piers.insert(piers.begin(),piers.end());
   m_bEnabled = true;
   m_bUpdateClosureKeys = true;
}

const std::set<PierIDType>& CSupportActivityBase::GetPiers() const
{
   return m_Piers;
}

bool CSupportActivityBase::HasPier(PierIDType pierID) const
{
   std::set<PierIDType>::const_iterator found( m_Piers.find(pierID) );
   return ( found != m_Piers.end() );
}

void CSupportActivityBase::RemovePier(PierIDType pierID)
{
   std::set<PierIDType>::iterator found( m_Piers.find(pierID) );
   if ( found != m_Piers.end() )
   {
      m_Piers.erase(found);
      m_bUpdateClosureKeys = true;
   }

   if ( m_TempSupports.size() == 0 && m_Piers.size() == 0 )
   {
      m_bEnabled = false;
   }
}

IndexType CSupportActivityBase::GetPierCount() const
{
   return m_Piers.size();
}

void CSupportActivityBase::AddTempSupport(SupportIDType tsID)
{
   m_TempSupports.insert(tsID);
   m_bEnabled = true;
   m_bUpdateClosureKeys = true;
}

void CSupportActivityBase::AddTempSupports(const std::vector<SupportIDType>& tempSupports)
{
   m_TempSupports.insert(tempSupports.begin(),tempSupports.end());
   m_bEnabled = true;
   m_bUpdateClosureKeys = true;
}

const std::set<SupportIDType>& CSupportActivityBase::GetTempSupports() const
{
   return m_TempSupports;
}

bool CSupportActivityBase::HasTempSupport(SupportIDType tsID) const
{
   std::set<SupportIDType>::const_iterator found( m_TempSupports.find(tsID) );
   return ( found != m_TempSupports.end() );
}

void CSupportActivityBase::RemoveTempSupport(SupportIDType tsID)
{
   std::set<SupportIDType>::const_iterator found( m_TempSupports.find(tsID) );
   if ( found != m_TempSupports.end() )
   {
      m_TempSupports.erase(found);
      m_bUpdateClosureKeys = true;
   }

   if ( m_TempSupports.size() == 0 && m_Piers.size() == 0 )
   {
      m_bEnabled = false;
   }
}

IndexType CSupportActivityBase::GetTemporarySupportCount() const
{
   return m_TempSupports.size();
}

const std::vector<CClosureKey>& CSupportActivityBase::GetClosureKeys(const CBridgeDescription2* pBridgeDesc) const
{
   if (m_bUpdateClosureKeys)
   {
      m_vClosureKeys.clear();
      const std::set<PierIDType>& vPierIDs(GetPiers());
      for (const auto& pierID : vPierIDs)
      {
         const CPierData2* pPier = pBridgeDesc->FindPier(pierID);
         const CGirderGroupData* pGroup = pPier->GetGirderGroup(pgsTypes::Ahead); // shouldn't matter which side
         GirderIndexType nGirders = pGroup->GetGirderCount();
         for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++)
         {
            const CClosureJointData* pClosureJoint = pPier->GetClosureJoint(gdrIdx);
            m_vClosureKeys.emplace_back(pClosureJoint->GetClosureKey());
         }
      }

      const std::set<SupportIDType>& vTempSupportIDs(GetTempSupports());
      for (const auto& tsID : vTempSupportIDs)
      {
         const CTemporarySupportData* pTS = pBridgeDesc->FindTemporarySupport(tsID);
         GirderIndexType nGirders = pTS->GetSpan()->GetGirderCount();
         for (GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++)
         {
            const CClosureJointData* pClosureJoint = pTS->GetClosureJoint(gdrIdx);
            m_vClosureKeys.emplace_back(pClosureJoint->GetClosureKey());
         }
      }

      std::sort(std::begin(m_vClosureKeys), std::end(m_vClosureKeys));
      m_vClosureKeys.erase(std::unique(std::begin(m_vClosureKeys), std::end(m_vClosureKeys)), std::end(m_vClosureKeys));
      m_bUpdateClosureKeys = false;
   }
   return m_vClosureKeys;
}

void CSupportActivityBase::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, GetUnitName());

   m_bEnabled = WBFL::System::Read<bool>(pStrLoad, _T("Enabled"));

   if ( m_bEnabled )
   {
      WBFL::System::BeginRequiredUnit(pStrLoad, _T("Piers"));

      IndexType N;
      N = WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount);
      for ( IndexType i = 0; i < N; i++ )
      {
         m_Piers.insert( WBFL::System::Read<IDType>(pStrLoad, _T("PierID")) );
      }

      pStrLoad->EndUnit();

      WBFL::System::BeginRequiredUnit(pStrLoad, _T("TempSupports"));
      N = WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount);
      for ( IndexType i = 0; i < N; i++ )
      {
         m_TempSupports.insert(WBFL::System::Read<IDType>(pStrLoad, _T("TempSupportID")));
      }

      pStrLoad->EndUnit();
   }

   LoadSubclassData(pStrLoad,pProgress);

   pStrLoad->EndUnit();
}

void CSupportActivityBase::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(GetUnitName(),GetUnitVersion());
   pStrSave->Property(_T("Enabled"), m_bEnabled);

   if ( m_bEnabled )
   {
      pStrSave->BeginUnit(_T("Piers"),1.0);
      
      pStrSave->Property(_T("Count"), m_Piers.size());

      std::set<PierIDType>::iterator pierIter(m_Piers.begin());
      std::set<PierIDType>::iterator pierIterEnd(m_Piers.end());
      for ( ; pierIter != pierIterEnd; pierIter++ )
      {
         pStrSave->Property(_T("PierID"), *pierIter);
      }
      pStrSave->EndUnit();

      pStrSave->BeginUnit(_T("TempSupports"),1.0);
      pStrSave->Property(_T("Count"), m_TempSupports.size());

      std::set<SupportIDType>::iterator tsIter(m_TempSupports.begin());
      std::set<SupportIDType>::iterator tsIterEnd(m_TempSupports.end());
      for ( ; tsIter != tsIterEnd; tsIter++ )
      {
         pStrSave->Property(_T("TempSupportID"), *tsIter);
      }
      pStrSave->EndUnit();
   }

   SaveSubclassData(pStrSave,pProgress);

   pStrSave->EndUnit();
}

void CSupportActivityBase::LoadSubclassData(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   // does nothing by default
}

void CSupportActivityBase::SaveSubclassData(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   // does nothing by default
}

void CSupportActivityBase::ClearCaches()
{
   m_bUpdateClosureKeys = true;
   m_vClosureKeys.clear();
}

void CSupportActivityBase::MakeCopy(const CSupportActivityBase& rOther)
{
   m_bEnabled     = rOther.m_bEnabled;
   m_Piers        = rOther.m_Piers;
   m_TempSupports = rOther.m_TempSupports;

   m_bUpdateClosureKeys = true;
   m_vClosureKeys = rOther.m_vClosureKeys;
}

void CSupportActivityBase::MakeAssignment(const CSupportActivityBase& rOther)
{
   MakeCopy(rOther);
}


////////////////////////////////////////////////////////////////
// CCastClosureJointActivity
////////////////////////////////////////////////////////////////
CCastClosureJointActivity::CCastClosureJointActivity()
{
   m_TotalCuringDuration = 7.0; // days
   m_ActiveCuringDuration = 3.0; // days (WSDOT Std Specs 6-02.3(11)
}

CCastClosureJointActivity::CCastClosureJointActivity(const CCastClosureJointActivity& rOther) :
CSupportActivityBase(rOther)
{
   MakeCopy(rOther);
}

CCastClosureJointActivity& CCastClosureJointActivity::operator= (const CCastClosureJointActivity& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

bool CCastClosureJointActivity::operator==(const CCastClosureJointActivity& rOther) const
{
   if ( CSupportActivityBase::operator !=(rOther) )
   {
      return false;
   }

   if ( !IsEqual(m_TotalCuringDuration,rOther.m_TotalCuringDuration) )
   {
      return false;
   }

   if ( !IsEqual(m_ActiveCuringDuration,rOther.m_ActiveCuringDuration) )
   {
      return false;
   }

   return true;
}

bool CCastClosureJointActivity::operator!=(const CCastClosureJointActivity& rOther) const
{
   return !operator==(rOther);
}

Float64 CCastClosureJointActivity::GetTotalCuringDuration() const
{
   return m_TotalCuringDuration;
}

void CCastClosureJointActivity::SetTotalCuringDuration(Float64 duration)
{
   m_TotalCuringDuration = duration;
}

void CCastClosureJointActivity::SetActiveCuringDuration(Float64 duration)
{
   m_ActiveCuringDuration = duration;
}

Float64 CCastClosureJointActivity::GetActiveCuringDuration() const
{
   return m_ActiveCuringDuration;
}

void CCastClosureJointActivity::MakeCopy(const CCastClosureJointActivity& rOther)
{
   m_TotalCuringDuration = rOther.m_TotalCuringDuration;
   m_ActiveCuringDuration = rOther.m_ActiveCuringDuration;
}

void CCastClosureJointActivity::MakeAssignment(const CCastClosureJointActivity& rOther)
{
   CSupportActivityBase::MakeAssignment(rOther);
   MakeCopy(rOther);
}

void CCastClosureJointActivity::LoadSubclassData(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   if ( m_bEnabled )
   {
      m_TotalCuringDuration = WBFL::System::Read<Float64>(pStrLoad, _T("AgeAtContinuity"));

      Float64 version = pStrLoad->GetVersion();
      if ( 1 < version )
      {
         // added in version
         m_ActiveCuringDuration = WBFL::System::Read<Float64>(pStrLoad, _T("CuringDuration"));
      }
      else
      {
         m_ActiveCuringDuration = m_TotalCuringDuration;
      }
   }
}

void CCastClosureJointActivity::SaveSubclassData(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   if ( m_bEnabled )
   {
      pStrSave->Property(_T("AgeAtContinuity"), m_TotalCuringDuration);
      pStrSave->Property(_T("CuringDuration"), m_ActiveCuringDuration);
   }
}

