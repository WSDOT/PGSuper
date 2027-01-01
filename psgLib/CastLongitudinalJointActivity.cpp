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
#include <PsgLib\CastLongitudinalJointActivity.h>

CCastLongitudinalJointActivity::CCastLongitudinalJointActivity()
{
   m_ActiveCuringDuration = 1.0; // days
   m_TotalCuringDuration = 1.0; // days
   m_bEnabled = false;
}

CCastLongitudinalJointActivity::~CCastLongitudinalJointActivity()
{
}

bool CCastLongitudinalJointActivity::operator==(const CCastLongitudinalJointActivity& rOther) const
{
   if ( m_bEnabled != rOther.m_bEnabled )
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

bool CCastLongitudinalJointActivity::operator!=(const CCastLongitudinalJointActivity& rOther) const
{
   return !operator==(rOther);
}

void CCastLongitudinalJointActivity::Enable(bool bEnable)
{
   m_bEnabled = bEnable;
}

bool CCastLongitudinalJointActivity::IsEnabled() const
{
   return m_bEnabled;
}

void CCastLongitudinalJointActivity::SetTotalCuringDuration(Float64 duration)
{
   m_TotalCuringDuration = duration;
}

Float64 CCastLongitudinalJointActivity::GetTotalCuringDuration() const
{
   return m_TotalCuringDuration;
}

void CCastLongitudinalJointActivity::SetActiveCuringDuration(Float64 duration)
{
   m_ActiveCuringDuration = duration;
}

Float64 CCastLongitudinalJointActivity::GetActiveCuringDuration() const
{
   return m_ActiveCuringDuration;
}

void CCastLongitudinalJointActivity::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("CastLongitudinalJoint"));

   Float64 version = pStrLoad->GetVersion();

   m_bEnabled = WBFL::System::Read<bool>(pStrLoad, _T("Enabled"));

   if ( m_bEnabled )
   {
      m_TotalCuringDuration = WBFL::System::Read<Float64>(pStrLoad, _T("AgeAtContinuity"));

      m_ActiveCuringDuration = WBFL::System::Read<Float64>(pStrLoad, _T("CuringDuration"));
   }

   pStrLoad->EndUnit();
}

void CCastLongitudinalJointActivity::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("CastLongitudinalJoint"),1.0);
   pStrSave->Property(_T("Enabled"), m_bEnabled);
   if ( m_bEnabled )
   {
      pStrSave->Property(_T("AgeAtContinuity"), m_TotalCuringDuration);
      pStrSave->Property(_T("CuringDuration"), m_ActiveCuringDuration); // added in version 2
   }
   pStrSave->EndUnit();
}
