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
#include <PsgLib\DeckPoint.h>
#include <Units\Convert.h>
#include <StdIo.h>

#include <WbflAtlExt.h>

/****************************************************************************
CLASS
   CDeckPoint
****************************************************************************/


CDeckPoint::CDeckPoint()
{
   Station = 0;
   LeftEdge = 0;
   RightEdge = 0;
   MeasurementType = pgsTypes::omtBridge;
   LeftTransitionType = pgsTypes::dptLinear;
   RightTransitionType = pgsTypes::dptLinear;
}

bool CDeckPoint::operator == (const CDeckPoint& rOther) const
{
   if ( !IsEqual(Station,rOther.Station) )
   {
      return false;
   }

   if ( !IsEqual(LeftEdge,rOther.LeftEdge) )
   {
      return false;
   }
   
   if ( !IsEqual(RightEdge,rOther.RightEdge) )
   {
      return false;
   }

   if ( MeasurementType != rOther.MeasurementType )
   {
      return false;
   }

   if ( LeftTransitionType != rOther.LeftTransitionType )
   {
      return false;
   }

   if ( RightTransitionType != rOther.RightTransitionType )
   {
      return false;
   }

   return true;
}

bool CDeckPoint::operator != (const CDeckPoint& rOther) const
{
   return !operator==( rOther );
}

bool CDeckPoint::operator < (const CDeckPoint& rOther) const
{
   return Station < rOther.Station;
}

void CDeckPoint::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("DeckPoint"));
   Float64 version = pStrLoad->GetVersion();


   Station = WBFL::System::Read<Float64>(pStrLoad, _T("Station"));

   LeftEdge = WBFL::System::Read<Float64>(pStrLoad, _T("LeftEdge"));

   RightEdge = WBFL::System::Read<Float64>(pStrLoad, _T("RightEdge"));

   MeasurementType = (pgsTypes::OffsetMeasurementType)WBFL::System::Read<Int32>(pStrLoad, _T("MeasurementType"));

   LeftTransitionType = (pgsTypes::DeckPointTransitionType)WBFL::System::Read<Int32>(pStrLoad, _T("LeftTransitionType"));

   RightTransitionType = (pgsTypes::DeckPointTransitionType)WBFL::System::Read<Int32>(pStrLoad, _T("RightTransitionType"));

   pStrLoad->EndUnit();
}

Float64 CDeckPoint::GetWidth() const
{
   return RightEdge + LeftEdge;
}

void CDeckPoint::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("DeckPoint"),1.0);

   pStrSave->Property(_T("Station"), Station);
   pStrSave->Property(_T("LeftEdge"), LeftEdge);
   pStrSave->Property(_T("RightEdge"), RightEdge);
   pStrSave->Property(_T("MeasurementType"), MeasurementType);
   pStrSave->Property(_T("LeftTransitionType"), LeftTransitionType);
   pStrSave->Property(_T("RightTransitionType"), RightTransitionType);

   pStrSave->EndUnit();
}

