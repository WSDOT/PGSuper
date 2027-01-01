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
#include <PsgLib\DebondData.h>

CDebondData::CDebondData() :
   strandTypeGridIdx(INVALID_INDEX)
{ 
   Length[pgsTypes::metStart] = 0.0;
   Length[pgsTypes::metEnd] = 0.0;
}

void CDebondData::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrLoad->BeginUnit(_T("DebondInfo"));

   Float64 version = pStrLoad->GetVersion();


   if (1.0 < version)
   {
      needsConversion = false;

      strandTypeGridIdx = WBFL::System::Read<IndexType>(pStrLoad, _T("Strand"));
   }
   else
   {
      // Old version - we will need to convert to grid index in CProjectAgentImp::ConvertLegacyDebondData
      needsConversion = true;

       // save only index 1 - old version was indexed to total filled strands 
      strandTypeGridIdx = WBFL::System::Read<IndexType>(pStrLoad, _T("Strand1"));

      (void)WBFL::System::Read<IndexType>(pStrLoad, _T("Strand2"));
   }

   Length[pgsTypes::metStart] = WBFL::System::Read<Float64>(pStrLoad, _T("Length1"));

   Length[pgsTypes::metEnd] = WBFL::System::Read<Float64>(pStrLoad, _T("Length2"));

   pStrLoad->EndUnit();
}

void CDebondData::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress) const
{
   pStrSave->BeginUnit(_T("DebondInfo"),2.0);
   pStrSave->Property(_T("Strand"), strandTypeGridIdx);
   pStrSave->Property(_T("Length1"), Length[pgsTypes::metStart]);
   pStrSave->Property(_T("Length2"), Length[pgsTypes::metEnd]);
   pStrSave->EndUnit();
}

bool CDebondData::operator==(const CDebondData& rOther) const
{
   if ( strandTypeGridIdx != rOther.strandTypeGridIdx )
   {
      return false;
   }

   for ( int i = 0; i < 2; i++ )
   {
      if ( Length[i] != rOther.Length[i] )
      {
         return false;
      }
   }

   return true;
}

bool CDebondData::operator!=(const CDebondData& rOther) const
{
   return !CDebondData::operator==(rOther);
}
