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
#include <PsgLib\ColumnData.h>

/****************************************************************************
CLASS
   CColumnData
****************************************************************************/

CColumnData::CColumnData(CPierData2* pPier) :
m_pPier(pPier)
{
   m_HeightMeasurementType = chtHeight;
   m_Height = WBFL::Units::ConvertToSysUnits(20.0,WBFL::Units::Measure::Feet);

   m_ShapeType = cstCircle;
   m_D1 = WBFL::Units::ConvertToSysUnits(4.0,WBFL::Units::Measure::Feet);
   m_D2 = m_D1;

   m_TransverseFixity = pgsTypes::ctftTopFixedBottomFixed;
}

CColumnData::CColumnData(const CColumnData& rOther)
{
   MakeCopy(rOther);
}

CColumnData::~CColumnData()
{
}

CColumnData& CColumnData::operator= (const CColumnData& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

bool CColumnData::operator==(const CColumnData& rOther) const
{
   if ( m_HeightMeasurementType != rOther.m_HeightMeasurementType )
   {
      return false;
   }

   if ( !IsEqual(m_Height,rOther.m_Height) )
   {
      return false;
   }

   if ( m_ShapeType != rOther.m_ShapeType )
   {
      return false;
   }

   if ( !IsEqual(m_D1,rOther.m_D1) )
   {
      return false;
   }

   if ( m_ShapeType == cstRectangle && !IsEqual(m_D2,rOther.m_D2) )
   {
      return false;
   }

   if ( m_TransverseFixity != rOther.m_TransverseFixity )
   {
      return false;
   }

   return true;
}

bool CColumnData::operator!=(const CColumnData& rOther) const
{
   return !operator==(rOther);
}

void CColumnData::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("Column"),2.0);

   pStrSave->Property(_T("Height"), m_Height);
   pStrSave->Property(_T("HeightMeasurement"), m_HeightMeasurementType);
   pStrSave->Property(_T("Shape"), m_ShapeType);
   pStrSave->Property(_T("D1"), m_D1);
   pStrSave->Property(_T("D2"), m_D2);
   pStrSave->Property(_T("TransverseFixity"), m_TransverseFixity); // added in version 2

   pStrSave->EndUnit(); // Column
}

void CColumnData::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("Column"));

   Float64 version = pStrLoad->GetVersion();

   m_Height = WBFL::System::Read<Float64>(pStrLoad, _T("Height"));

   m_HeightMeasurementType = (ColumnHeightMeasurementType)WBFL::System::Read<Int32>(pStrLoad, _T("HeightMeasurement"));

   m_ShapeType = (ColumnShapeType)WBFL::System::Read<Int32>(pStrLoad, _T("Shape"));

   m_D1 = WBFL::System::Read<Float64>(pStrLoad, _T("D1"));

   m_D2 = WBFL::System::Read<Float64>(pStrLoad, _T("D2"));

   if ( 1 < version )
   {
      m_TransverseFixity = (pgsTypes::ColumnTransverseFixityType)WBFL::System::Read<Int32>(pStrLoad, _T("TransverseFixity"));
   }

   pStrLoad->EndUnit(); // Column

   PGS_ASSERT_VALID;
}

void CColumnData::SetPier(CPierData2* pPier)
{
   m_pPier = pPier;
}

const CPierData2* CColumnData::GetPier() const
{
   return m_pPier;
}

CPierData2* CColumnData::GetPier()
{
   return m_pPier;
}

void CColumnData::MakeCopy(const CColumnData& rOther)
{
   m_pPier = rOther.m_pPier;
   m_HeightMeasurementType = rOther.m_HeightMeasurementType;
   m_Height = rOther.m_Height;

   m_ShapeType = rOther.m_ShapeType;
   m_D1 = rOther.m_D1;
   m_D2 = rOther.m_D2;

   m_TransverseFixity = rOther.m_TransverseFixity;

   PGS_ASSERT_VALID;
}

void CColumnData::MakeAssignment(const CColumnData& rOther)
{
   MakeCopy( rOther );
}

void CColumnData::SetColumnHeightMeasurementType(ColumnHeightMeasurementType heightMeasure)
{
   m_HeightMeasurementType = heightMeasure;
}

CColumnData::ColumnHeightMeasurementType CColumnData::GetColumnHeightMeasurementType() const
{
   return m_HeightMeasurementType;
}

void CColumnData::SetColumnHeight(Float64 h,ColumnHeightMeasurementType heightMeasure)
{
   m_Height = h;
   m_HeightMeasurementType = heightMeasure;
}

void CColumnData::SetColumnHeight(Float64 h)
{
   m_Height = h;
}

Float64 CColumnData::GetColumnHeight() const
{
   return m_Height;
}

void CColumnData::SetColumnShape(CColumnData::ColumnShapeType shapeType)
{
   m_ShapeType = shapeType;
}

CColumnData::ColumnShapeType CColumnData::GetColumnShape() const
{
   return m_ShapeType;
}

void CColumnData::SetColumnDimensions(Float64 D1,Float64 D2)
{
   m_D1 = D1;
   m_D2 = D2;
}

void CColumnData::GetColumnDimensions(Float64* pD1,Float64* pD2) const
{
   *pD1 = m_D1;
   *pD2 = m_D2;
}

void CColumnData::SetTransverseFixity(pgsTypes::ColumnTransverseFixityType columnFixity)
{
   m_TransverseFixity = columnFixity;
}

pgsTypes::ColumnTransverseFixityType CColumnData::GetTransverseFixity() const
{
   return m_TransverseFixity;
}

#if defined _DEBUG
void CColumnData::AssertValid() const
{
}
#endif
