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
#include <PsgLib\HorizontalInterfaceZoneData.h>
#include <Units\Convert.h>
#include <LRFD\RebarPool.h>
#include <StdIo.h>
#include <StrData.cpp>
#include <comdef.h> // for _variant_t

CHorizontalInterfaceZoneData::CHorizontalInterfaceZoneData():
ZoneNum(0),
BarSpacing(0),
ZoneLength(0),
BarSize(WBFL::Materials::Rebar::Size::bsNone),
nBars()
{
}

CHorizontalInterfaceZoneData::~CHorizontalInterfaceZoneData()
{
}

bool CHorizontalInterfaceZoneData::operator == (const CHorizontalInterfaceZoneData& rOther) const
{
   if ( ZoneNum != rOther.ZoneNum )
      return false;

   if ( !IsEqual(BarSpacing, rOther.BarSpacing) )
      return false;

   if ( !IsEqual(ZoneLength, rOther.ZoneLength ))
      return false;

   if ( BarSize != rOther.BarSize )
      return false;

   if ( nBars != rOther.nBars )
      return false;

   return true;
}

bool CHorizontalInterfaceZoneData::operator != (const CHorizontalInterfaceZoneData& rOther) const
{
   return !operator==( rOther );
}

void CHorizontalInterfaceZoneData::Load(WBFL::System::IStructuredLoad* pStrLoad)
{
   if ( pStrLoad->BeginUnit(_T("HorizontalInterfaceZoneData")) )
   {
      Float64 version = pStrLoad->GetVersion();
      if ( 1.0 < version )
         THROW_LOAD(BadVersion,pStrLoad);

      WBFL::System::Read(pStrLoad, _T("ZoneNum"), &ZoneNum);

      WBFL::System::Read(pStrLoad, _T("ZoneLength"), &ZoneLength);

      WBFL::System::Read(pStrLoad, _T("BarSpacing"), &BarSpacing);

      BarSizeType key;
      WBFL::System::Read(pStrLoad, _T("BarSize"), &key);

      BarSize = WBFL::Materials::Rebar::Size(key);

      WBFL::System::Read(pStrLoad, _T("nBars"), &nBars);

      pStrLoad->EndUnit();
   }
   else
   {
      THROW_LOAD(InvalidFileFormat,pStrLoad);
   }
}

void CHorizontalInterfaceZoneData::Save(WBFL::System::IStructuredSave* pStrSave)
{
   pStrSave->BeginUnit(_T("HorizontalInterfaceZoneData"),1.0);
   pStrSave->Property(_T("ZoneNum"),    ZoneNum );
   pStrSave->Property(_T("ZoneLength"), ZoneLength );
   pStrSave->Property(_T("BarSpacing"), BarSpacing );
   pStrSave->Property(_T("BarSize"),(long)BarSize );
   pStrSave->Property(_T("nBars"),   nBars );
   pStrSave->EndUnit();
}
