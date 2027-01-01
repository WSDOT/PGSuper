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
#include <PsgLib\PierPointData.h>
#include <cmath>

/****************************************************************************
CLASS
   CPierPointData
****************************************************************************/

CPierPointData::CPierPointData(CPierData2* pPier) :
m_pPier(pPier)
{
   m_X = WBFL::Units::ConvertToSysUnits(0.0,WBFL::Units::Measure::Feet);
   m_Y = WBFL::Units::ConvertToSysUnits(10.0,WBFL::Units::Measure::Feet);
}

CPierPointData::CPierPointData(const CPierPointData& rOther)
{
   MakeCopy(rOther);
}

CPierPointData::~CPierPointData()
{
}

CPierPointData& CPierPointData::operator= (const CPierPointData& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

bool CPierPointData::operator==(const CPierPointData& rOther) const
{
   if ( !IsEqual(m_X,rOther.m_X) )
   {
      return false;
   }

   if ( !IsEqual(m_Y,rOther.m_Y) )
   {
      return false;
   }

   return m_TransitionType == rOther.m_TransitionType && IsEqual(m_Radius, rOther.m_Radius) &&
       m_IsEndPoint == rOther.m_IsEndPoint;
}

bool CPierPointData::operator!=(const CPierPointData& rOther) const
{
   return !operator==(rOther);
}

void CPierPointData::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("PierPoint"),1.0);

   pStrSave->Property(_T("X"), m_X);
   pStrSave->Property(_T("Y"), m_Y);
   pStrSave->Property(_T("Transition"), m_TransitionType);
   pStrSave->Property(_T("Radius"), m_Radius);

   pStrSave->Property(_T("EndPoint"), m_IsEndPoint);

   pStrSave->EndUnit(); // Pier Point
}

void CPierPointData::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("PierPoint"));


   m_X = WBFL::System::Read<Float64>(pStrLoad, _T("X"));

   m_Y = WBFL::System::Read<Float64>(pStrLoad, _T("Y"));
   const auto transitionValue = WBFL::System::Read<Int32>(pStrLoad, _T("Transition"));
   if (transitionValue < ttStraight || transitionValue > ttArcDownward) THROW_LOAD(InvalidFileFormat,pStrLoad);
   m_TransitionType = static_cast<TransitionType>(transitionValue);
   m_Radius = WBFL::System::Read<Float64>(pStrLoad, _T("Radius"));
   if (!std::isfinite(m_Radius) || m_Radius < 0 ||
       (m_TransitionType != ttStraight && m_Radius == 0)) THROW_LOAD(InvalidFileFormat,pStrLoad);
   m_IsEndPoint = WBFL::System::Read<bool>(pStrLoad, _T("EndPoint"));

   pStrLoad->EndUnit(); // Pier Point

   PGS_ASSERT_VALID;
}

void CPierPointData::SetPier(CPierData2* pPier)
{
   m_pPier = pPier;
}

const CPierData2* CPierPointData::GetPier() const
{
   return m_pPier;
}

CPierData2* CPierPointData::GetPier()
{
   return m_pPier;
}

void CPierPointData::MakeCopy(const CPierPointData& rOther)
{
   m_pPier = rOther.m_pPier;
   m_X = rOther.m_X;
   m_Y = rOther.m_Y;
   m_TransitionType = rOther.m_TransitionType;
   m_Radius = rOther.m_Radius;
   m_IsEndPoint = rOther.m_IsEndPoint;

   PGS_ASSERT_VALID;
}

void CPierPointData::MakeAssignment(const CPierPointData& rOther)
{
   MakeCopy( rOther );
}

void CPierPointData::Set_X(Float64 ppX)
{
   m_X = ppX;
}

Float64 CPierPointData::Get_X() const
{
   return m_X;
}

void CPierPointData::Set_Y(Float64 ppY)
{
   m_Y = ppY;
}

Float64 CPierPointData::Get_Y() const
{
   return m_Y;
}

void CPierPointData::SetTransition(TransitionType type, Float64 radius)
{
   m_TransitionType = type;
   m_Radius = type == ttStraight ? 0 : radius;
}

CPierPointData::TransitionType CPierPointData::GetTransitionType() const
{
   return m_TransitionType;
}

Float64 CPierPointData::GetRadius() const
{
   return m_Radius;
}

void CPierPointData::UpdateEndPoint(std::vector<CPierPointData>& points, Float64 length, Float64 depth)
{
   if (points.empty() || !points.back().IsEndPoint())
   {
      CPierPointData endPoint;
      endPoint.SetEndPoint(true);
      points.push_back(endPoint);
   }
   points.back().Set_X(length);
   points.back().Set_Y(depth);
}

#if defined _DEBUG
void CPierPointData::AssertValid() const
{
}
#endif
