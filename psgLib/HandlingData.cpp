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
#include <System/InputRules.h>
#include <PsgLib\HandlingData.h>

/****************************************************************************
CLASS
   CHandlingData
****************************************************************************/


CHandlingData::CHandlingData()
{
   LeftReleasePoint     = -1; // -1 means supported at left end at release
   RightReleasePoint    = -1; // -1 means supported at right end at release
   LeftStoragePoint     = -1; // -1 means storage at final bearing locations
   RightStoragePoint    = -1; // -1 means storage at final bearing locations
   LeftLiftPoint        = 0;
   RightLiftPoint       = 0;
   LeadingSupportPoint  = 0;
   TrailingSupportPoint = 0;
   pHaulTruckLibraryEntry = nullptr;
}

bool CHandlingData::operator==(const CHandlingData& rOther) const
{
   if ( !IsEqual(LeftReleasePoint,rOther.LeftReleasePoint) )
   {
      return false;
   }

   if ( !IsEqual(RightReleasePoint,rOther.RightReleasePoint) )
   {
      return false;
   }

   if ( !IsEqual(LeftStoragePoint,rOther.LeftStoragePoint) )
   {
      return false;
   }

   if ( !IsEqual(RightStoragePoint,rOther.RightStoragePoint) )
   {
      return false;
   }

   if ( !IsEqual(LeftLiftPoint,rOther.LeftLiftPoint) )
   {
      return false;
   }

   if ( !IsEqual(RightLiftPoint,rOther.RightLiftPoint) )
   {
      return false;
   }

   if ( !IsEqual(LeadingSupportPoint,rOther.LeadingSupportPoint) )
   {
      return false;
   }

   if ( !IsEqual(TrailingSupportPoint,rOther.TrailingSupportPoint) )
   {
      return false;
   }

   if ( HaulTruckName != rOther.HaulTruckName )
   {
      return false;
   }

   return true;
}

bool CHandlingData::operator!=(const CHandlingData& rOther) const
{
   return !operator==(rOther);
}

void CHandlingData::Validate(WBFL::System::ValidationReport& report) const
{
   using namespace WBFL::System;

   // Some support points have codes in place of a distance: -1 and -2 at release (end of the girder, bearing), -1 in storage (bearing)
   auto isReleasePoint = [](Float64 x) { return IsZeroOrMore(x) || IsEqual(x, -1.0) || IsEqual(x, -2.0); };
   auto isStoragePoint = [](Float64 x) { return IsZeroOrMore(x) || IsEqual(x, -1.0); };

   if (!isReleasePoint(LeftReleasePoint) || !isReleasePoint(RightReleasePoint))
   {
      report.AddError(_T("PGS.Handling.ReleasePoint"), _T("The distance from the end of the girder to a support at release can't be less than zero."), { {_T("left"), LeftReleasePoint}, {_T("right"), RightReleasePoint} });
   }

   if (!isStoragePoint(LeftStoragePoint) || !isStoragePoint(RightStoragePoint))
   {
      report.AddError(_T("PGS.Handling.StoragePoint"), _T("The distance from the end of the girder to a storage support can't be less than zero."), { {_T("left"), LeftStoragePoint}, {_T("right"), RightStoragePoint} });
   }

   RequireZeroOrMore(report, LeftLiftPoint, _T("PGS.Handling.LeftLiftPoint"), _T("The distance from the left end of the girder to the lifting point"));
   RequireZeroOrMore(report, RightLiftPoint, _T("PGS.Handling.RightLiftPoint"), _T("The distance from the right end of the girder to the lifting point"));
   RequireZeroOrMore(report, LeadingSupportPoint, _T("PGS.Handling.LeadingOverhang"), _T("The leading overhang"));
   RequireZeroOrMore(report, TrailingSupportPoint, _T("PGS.Handling.TrailingOverhang"), _T("The trailing overhang"));
}

void CHandlingData::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("HandlingData"));

   Float64 version = pStrLoad->GetVersion();

   if ( 2.0 < version )
   {
      LeftReleasePoint = WBFL::System::Read<Float64>(pStrLoad, _T("LeftReleasePoint"));

      RightReleasePoint = WBFL::System::Read<Float64>(pStrLoad, _T("RightReleasePoint"));
   }

   if ( 1.0 < version )
   {
      LeftStoragePoint = WBFL::System::Read<Float64>(pStrLoad, _T("LeftStoragePoint"));

      RightStoragePoint = WBFL::System::Read<Float64>(pStrLoad, _T("RightStoragePoint"));
   }

   LeftLiftPoint = WBFL::System::Read<Float64>(pStrLoad, _T("LeftLiftPoint"));

   RightLiftPoint = WBFL::System::Read<Float64>(pStrLoad, _T("RightLiftPoint"));

   LeadingSupportPoint = WBFL::System::Read<Float64>(pStrLoad, _T("LeadingSupportPoint"));

   TrailingSupportPoint = WBFL::System::Read<Float64>(pStrLoad, _T("TrailingSupportPoint"));

   if ( 3 < version )
   {
      // added in version 4
      HaulTruckName = WBFL::System::Read<std::_tstring>(pStrLoad, _T("HaulTruck"));
   }

   pStrLoad->EndUnit(); // HandlingData
}

void CHandlingData::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("HandlingData"),4.0);
   pStrSave->Property(_T("LeftReleasePoint"), LeftReleasePoint); // added in version 3
   pStrSave->Property(_T("RightReleasePoint"), RightReleasePoint); // added in version 3
   pStrSave->Property(_T("LeftStoragePoint"), LeftStoragePoint); // added in version 2
   pStrSave->Property(_T("RightStoragePoint"), RightStoragePoint); // added in version 2
   pStrSave->Property(_T("LeftLiftPoint"), LeftLiftPoint);
   pStrSave->Property(_T("RightLiftPoint"), RightLiftPoint);
   pStrSave->Property(_T("LeadingSupportPoint"), LeadingSupportPoint);
   pStrSave->Property(_T("TrailingSupportPoint"), TrailingSupportPoint);
   pStrSave->Property(_T("HaulTruck"), HaulTruckName.c_str()); // added in version 4
   pStrSave->EndUnit(); // HandlingData
}

#if defined _DEBUG
void CHandlingData::AssertValid()
{
   //ATLASSERT(!HaulTruckName.empty());
}
#endif
