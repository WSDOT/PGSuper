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
#include "resource.h"
#include <PsgLib\Keys.h>
#include <PsgLib\GirderLabel.h>

CGirderKey::CGirderKey(GroupIndexType grpIdx,GirderIndexType gdrIdx) : groupIndex(grpIdx), girderIndex(gdrIdx)
{
}

bool CGirderKey::IsEqual(const CGirderKey& other) const
{
   if ( (groupIndex   == other.groupIndex)  && 
        (girderIndex  == other.girderIndex) )
   {
      return true;
   }

   return false;
}

bool CGirderKey::operator==(const CGirderKey& other) const
{
   if ( (groupIndex   == other.groupIndex   || groupIndex   == ALL_GROUPS)  && 
        (girderIndex  == other.girderIndex  || girderIndex  == ALL_GIRDERS) )
   {
      return true;
   }

   return false;
}

bool CGirderKey::operator!=(const CGirderKey& other) const
{
   return !operator==(other);
}

bool CGirderKey::operator<(const CGirderKey& other) const
{
   if ( groupIndex < other.groupIndex )
   {
      return true;
   }

   if ( other.groupIndex < groupIndex )
   {
      return false;
   }

   return girderIndex < other.girderIndex;
}

void CGirderKey::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("GirderKey"),1.0);
   pStrSave->Property(_T("GroupIndex"), groupIndex);
   pStrSave->Property(_T("GirderIndex"), girderIndex);
   pStrSave->EndUnit();
}

void CGirderKey::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrLoad->BeginUnit(_T("GirderKey"));
   
   groupIndex = static_cast<Int16>(WBFL::System::Read<Int64>(pStrLoad, _T("GroupIndex")));
   
   girderIndex = static_cast<Int16>(WBFL::System::Read<Int64>(pStrLoad, _T("GirderIndex")));

   pStrLoad->EndUnit();
}


CSegmentKey::CSegmentKey(GroupIndexType grpIdx,GirderIndexType gdrIdx,SegmentIndexType segIdx) : CGirderKey(grpIdx,gdrIdx), segmentIndex(segIdx) 
{
}

CSegmentKey::CSegmentKey(const CGirderKey& other,SegmentIndexType segIdx) : CGirderKey(other), segmentIndex(segIdx)
{
}

bool CSegmentKey::IsEqual(const CSegmentKey& other) const
{
   if ( (groupIndex   == other.groupIndex)  && 
        (girderIndex  == other.girderIndex) && 
        (segmentIndex == other.segmentIndex) )
   {
      return true;
   }

   return false;
}

bool CSegmentKey::operator==(const CSegmentKey& other) const
{
   if ( (groupIndex   == other.groupIndex   || groupIndex   == ALL_GROUPS)  && 
        (girderIndex  == other.girderIndex  || girderIndex  == ALL_GIRDERS) && 
        (segmentIndex == other.segmentIndex || segmentIndex == ALL_SEGMENTS) )
   {
      return true;
   }

   return false;
}

bool CSegmentKey::operator!=(const CSegmentKey& other) const
{
   return !operator==(other);
}

bool CSegmentKey::operator<(const CSegmentKey& other) const
{
   if ( groupIndex < other.groupIndex )
   {
      return true;
   }

   if ( other.groupIndex < groupIndex )
   {
      return false;
   }

   if ( girderIndex < other.girderIndex )
   {
      return true;
   }

   if ( other.girderIndex < girderIndex )
   {
      return false;
   }

   return segmentIndex < other.segmentIndex;
}

void CSegmentKey::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("SegmentKey"),1.0);
   pStrSave->Property(_T("GroupIndex"), groupIndex);
   pStrSave->Property(_T("GirderIndex"), girderIndex);
   pStrSave->Property(_T("SegmentIndex"), segmentIndex);
   pStrSave->EndUnit();
}

void CSegmentKey::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrLoad->BeginUnit(_T("SegmentKey"));
   
   groupIndex = static_cast<Int16>(WBFL::System::Read<Int64>(pStrLoad, _T("GroupIndex")));
   
   girderIndex = static_cast<Int16>(WBFL::System::Read<Int64>(pStrLoad, _T("GirderIndex")));
   
   segmentIndex = static_cast<Int16>(WBFL::System::Read<Int64>(pStrLoad, _T("SegmentIndex")));

   pStrLoad->EndUnit();
}


CSpanKey::CSpanKey(SpanIndexType spanIdx,GirderIndexType gdrIdx) : spanIndex(spanIdx), girderIndex(gdrIdx) 
{
}

bool CSpanKey::IsEqual(const CSpanKey& other) const
{
   if ( (spanIndex    == other.spanIndex)  && 
        (girderIndex  == other.girderIndex) )
   {
      return true;
   }

   return false;
}

bool CSpanKey::operator==(const CSpanKey& other) const
{
   if ( (spanIndex    == other.spanIndex    || spanIndex    == ALL_SPANS)  && 
        (girderIndex  == other.girderIndex  || girderIndex  == ALL_GIRDERS) )
   {
      return true;
   }

   return false;
}

bool CSpanKey::operator!=(const CSpanKey& other) const
{
   return !operator==(other);
}

bool CSpanKey::operator<(const CSpanKey& other) const
{
   if ( spanIndex < other.spanIndex )
   {
      return true;
   }

   if ( other.spanIndex < spanIndex )
   {
      return false;
   }

   return girderIndex < other.girderIndex;
}

void CSpanKey::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("SpanKey"),1.0);
   pStrSave->Property(_T("SpanIndex"), spanIndex);
   pStrSave->Property(_T("GirderIndex"), girderIndex);
   pStrSave->EndUnit();
}

void CSpanKey::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrLoad->BeginUnit(_T("SpanKey"));
   
   spanIndex = WBFL::System::Read<IndexType>(pStrLoad, _T("SpanIndex"));
   
   girderIndex = WBFL::System::Read<IndexType>(pStrLoad, _T("GirderIndex"));

   pStrLoad->EndUnit();
}

CGirderTendonKey::CGirderTendonKey(const CGirderKey& girderKey,DuctIndexType ductIdx) :
girderKey(girderKey),ductIdx(ductIdx),girderID(INVALID_ID)
{
   ASSERT_GIRDER_KEY(girderKey); // must be a specific girder key
   ATLASSERT(ductIdx != INVALID_INDEX);
}

CGirderTendonKey::CGirderTendonKey(GirderIDType girderID,DuctIndexType ductIdx) :
ductIdx(ductIdx),girderID(girderID)
{
   ATLASSERT(girderID != INVALID_ID);
   ATLASSERT(ductIdx != INVALID_INDEX);
}

bool CGirderTendonKey::operator==(const CGirderTendonKey& other) const
{
   if ( girderID == INVALID_ID )
   {
      return (girderKey == other.girderKey && ductIdx == other.ductIdx) ? true : false;
   }
   else
   {
      return (girderID == other.girderID && ductIdx == other.ductIdx) ? true : false;
   }
}

bool CGirderTendonKey::operator<(const CGirderTendonKey& other) const
{
   if ( girderKey.groupIndex != INVALID_INDEX && girderKey.girderIndex != INVALID_INDEX )
   {
      // do this based on girderKey if it is a valid girder key
      // this is the prefered even if girderID is a valid ID
      if ( girderKey < other.girderKey )
      {
         return true;
      }

      if ( girderKey.IsEqual(other.girderKey) && ductIdx < other.ductIdx )
      {
         return true;
      }
   }
   else
   {
      ATLASSERT(girderID != INVALID_ID);
      if ( girderID < other.girderID )
      {
         return true;
      }

      if ( girderID == other.girderID && ductIdx < other.ductIdx )
      {
         return true;
      }
   }

   return false;
}



CSegmentTendonKey::CSegmentTendonKey(const CSegmentKey& segmentKey, DuctIndexType ductIdx) :
   segmentKey(segmentKey), ductIdx(ductIdx), segmentID(INVALID_ID)
{
   ASSERT_SEGMENT_KEY(segmentKey); // must be a specific segment key
   ATLASSERT(ductIdx != INVALID_INDEX);
}

CSegmentTendonKey::CSegmentTendonKey(SegmentIDType segmentID, DuctIndexType ductIdx) :
   ductIdx(ductIdx), segmentID(segmentID)
{
   ATLASSERT(segmentID != INVALID_ID);
   ATLASSERT(ductIdx != INVALID_INDEX);
}

bool CSegmentTendonKey::operator==(const CSegmentTendonKey& other) const
{
   if (segmentID == INVALID_ID)
   {
      return (segmentKey == other.segmentKey && ductIdx == other.ductIdx) ? true : false;
   }
   else
   {
      return (segmentID == other.segmentID && ductIdx == other.ductIdx) ? true : false;
   }
}

bool CSegmentTendonKey::operator<(const CSegmentTendonKey& other) const
{
   if (segmentKey.groupIndex != INVALID_INDEX && segmentKey.girderIndex != INVALID_INDEX && segmentKey.segmentIndex != INVALID_INDEX)
   {
      // do this based on segmentKey if it is a valid segment key
      // this is the prefered even if segmentID is a valid ID
      if (segmentKey < other.segmentKey)
      {
         return true;
      }

      if (segmentKey.IsEqual(other.segmentKey) && ductIdx < other.ductIdx)
      {
         return true;
      }
   }
   else
   {
      ATLASSERT(segmentID != INVALID_ID);
      if (segmentID < other.segmentID)
      {
         return true;
      }

      if (segmentID == other.segmentID && ductIdx < other.ductIdx)
      {
         return true;
      }
   }

   return false;
}
