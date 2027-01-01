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
#include <PsgLib\GeometryControlActivity.h>

CGeometryControlActivity::CGeometryControlActivity()
{
   m_ActivityType = pgsTypes::gcaDisabled;
}

CGeometryControlActivity::CGeometryControlActivity(const CGeometryControlActivity& rOther)
{
   MakeCopy(rOther);
}

CGeometryControlActivity::~CGeometryControlActivity()
{
}

CGeometryControlActivity& CGeometryControlActivity::operator= (const CGeometryControlActivity& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

bool CGeometryControlActivity::operator==(const CGeometryControlActivity& rOther) const
{
   if (m_ActivityType != rOther.m_ActivityType)
   {
      return false;
   }

   return true;
}

bool CGeometryControlActivity::operator!=(const CGeometryControlActivity& rOther) const
{
   return !operator==(rOther);
}

bool CGeometryControlActivity::IsEnabled() const
{
   return m_ActivityType != pgsTypes::gcaDisabled;
}

void CGeometryControlActivity::Clear()
{
   m_ActivityType = pgsTypes::gcaDisabled;
}

void CGeometryControlActivity::SetGeometryControlEventType(pgsTypes::GeometryControlActivityType type)
{
   m_ActivityType = type;
}

pgsTypes::GeometryControlActivityType CGeometryControlActivity::GetGeometryControlEventType() const
{
   return m_ActivityType;
}

bool CGeometryControlActivity::IsGeometryControlEvent() const
{
   return m_ActivityType == pgsTypes::gcaGeometryControlEvent;
}

bool CGeometryControlActivity::IsSpecCheck() const
{
   // control event always gets check
   return m_ActivityType == pgsTypes::gcaGeometryControlEvent || m_ActivityType == pgsTypes::gcaSpecCheckEvent;
}

bool CGeometryControlActivity::IsReport() const
{
   // control event and spec check are always reported
   return IsEnabled();
}

void CGeometryControlActivity::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("GeometryControlActivity"));

   Float64 version = pStrLoad->GetVersion();

   m_ActivityType = (pgsTypes::GeometryControlActivityType)WBFL::System::Read<Int32>(pStrLoad, _T("ActivityType"));

   pStrLoad->EndUnit();
}

void CGeometryControlActivity::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("GeometryControlActivity"),1.0);
   pStrSave->Property(_T("ActivityType"), m_ActivityType);
   pStrSave->EndUnit();
}

void CGeometryControlActivity::MakeCopy(const CGeometryControlActivity& rOther)
{
   m_ActivityType = rOther.m_ActivityType;
}

void CGeometryControlActivity::MakeAssignment(const CGeometryControlActivity& rOther)
{
   MakeCopy(rOther);
}

void CGeometryControlActivity::Update()
{
   // Nothing to do here now
}