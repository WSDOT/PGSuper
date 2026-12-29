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
#include <WBFLTools/StructuredStorageShim.h>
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

HRESULT CApplyLoadActivity::Load(IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   CHRException hr;

   try
   {
      hr = pStrLoad->BeginUnit(_T("ApplyLoad"));

      Float64 version;
      pStrLoad->get_Version(&version);

      CComVariant var;
      var.vt = VT_BOOL;
      hr = pStrLoad->get_Property(_T("Enabled"),&var);
      m_bEnabled = (var.boolVal == VARIANT_TRUE ? true : false);

      if ( m_bEnabled )
      {
         if (2 < version )
         {
            // added in version 3
            hr = pStrLoad->get_Property(_T("ApplyIntermediateDiaphragmLoad"), &var);
            m_bApplyIntermediateDiaphragmLoad = (var.boolVal == VARIANT_TRUE ? true : false);
         }

         hr = pStrLoad->get_Property(_T("ApplyRailingSystemLoad"),&var);
         m_bApplyRailingSystemLoad = (var.boolVal == VARIANT_TRUE ? true : false);

         hr = pStrLoad->get_Property(_T("ApplyOverlayLoad"),&var);
         m_bApplyOverlayLoad = (var.boolVal == VARIANT_TRUE ? true : false);

         hr = pStrLoad->get_Property(_T("ApplyLiveLoad"),&var);
         m_bApplyLiveLoad = (var.boolVal == VARIANT_TRUE ? true : false);

         if ( 1 < version )
         {
            hr = pStrLoad->get_Property(_T("ApplyRatingLiveLoad"),&var);
            m_bApplyRatingLiveLoad = (var.boolVal == VARIANT_TRUE ? true : false);
         }

         pStrLoad->BeginUnit(_T("UserLoads"));
         var.vt = VT_INDEX;
         WBFL::Tools::ReadRequiredCount(pStrLoad, _T("Count"), &var);
         IndexType nLoads = VARIANT2INDEX(var);
         var.vt = VT_ID;
         for ( IndexType idx = 0; idx < nLoads; idx++ )
         {
            WBFL::Tools::ReadRequired(pStrLoad, _T("ID"),&var);
            m_UserLoads.insert( VARIANT2ID(var) );
         }
         pStrLoad->EndUnit();
      }

      pStrLoad->EndUnit();
   }
   catch (HRESULT)
   {
      ATLASSERT(false);
      THROW_LOAD(InvalidFileFormat,pStrLoad);
   };

   return S_OK;
}

HRESULT CApplyLoadActivity::Save(IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("ApplyLoad"),3.0);
   pStrSave->put_Property(_T("Enabled"),CComVariant(m_bEnabled));

   if ( m_bEnabled )
   {
      pStrSave->put_Property(_T("ApplyIntermediateDiaphragmLoad"), CComVariant(m_bApplyIntermediateDiaphragmLoad)); // added in verion 3
      pStrSave->put_Property(_T("ApplyRailingSystemLoad"),CComVariant(m_bApplyRailingSystemLoad));
      pStrSave->put_Property(_T("ApplyOverlayLoad"),CComVariant(m_bApplyOverlayLoad));
      pStrSave->put_Property(_T("ApplyLiveLoad"),CComVariant(m_bApplyLiveLoad));
      pStrSave->put_Property(_T("ApplyRatingLiveLoad"),CComVariant(m_bApplyRatingLiveLoad));

      pStrSave->BeginUnit(_T("UserLoads"),1.0);
      pStrSave->put_Property(_T("Count"),CComVariant(m_UserLoads.size()));
      std::set<IDType>::iterator iter(m_UserLoads.begin());
      std::set<IDType>::iterator end(m_UserLoads.end());
      for ( ; iter != end; iter++ )
      {
         pStrSave->put_Property(_T("ID"),CComVariant(*iter));
      }
      pStrSave->EndUnit();
   }

   pStrSave->EndUnit();

   return S_OK;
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
