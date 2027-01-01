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
#include <PsgLib/TemporarySupportData.h>
#include <PsgLib/SpanData2.h>
#include <PsgLib/PierData2.h>
#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/ClosureJointData.h>
#include <PsgLib/Helpers.h>


Float64 gs_DefaultGirderEndDistance2   = WBFL::Units::ConvertToSysUnits(6.0,WBFL::Units::Measure::Inch);
Float64 gs_DefaultGirderBearingOffset2 = WBFL::Units::ConvertToSysUnits(1.0,WBFL::Units::Measure::Feet);

/****************************************************************************
CLASS
   CTemporarySupportData
****************************************************************************/
CTemporarySupportData::CTemporarySupportData() :
   m_PrivateSlabOffset{0.0,0.0}
{
   m_ID    = INVALID_ID;
   m_Index = INVALID_INDEX;
   m_pSpan = nullptr;

   m_SupportType    = pgsTypes::ErectionTower;
   m_ConnectionType = pgsTypes::tsctContinuousSegment;

   m_Station = 0;
   m_strOrientation = _T("Normal");

   m_GirderEndDistance            = gs_DefaultGirderEndDistance2;
   m_EndDistanceMeasurementType   = ConnectionLibraryEntry::EndDistanceMeasurementType::FromBearingNormalToPier;

   m_GirderBearingOffset          = gs_DefaultGirderBearingOffset2;
   m_BearingOffsetMeasurementType = ConnectionLibraryEntry::BearingOffsetMeasurementType::NormalToPier;

   m_ElevationAdjustment = 0.0;

   m_Spacing.SetTemporarySupport(this);
}

CTemporarySupportData::CTemporarySupportData(const CTemporarySupportData& rOther)
{
   m_ID    = INVALID_ID;
   m_Index = INVALID_INDEX;
   m_pSpan = nullptr;

   m_Spacing.SetTemporarySupport(this);

   MakeCopy(rOther,true/*copy only data*/);
}

CTemporarySupportData::~CTemporarySupportData()
{
   RemoveFromTimeline();
}

void CTemporarySupportData::RemoveFromTimeline()
{
   if ( m_pSpan )
   {
      CTimelineManager* pTimelineMgr = m_pSpan->GetBridgeDescription()->GetTimelineManager();

      EventIndexType erectionEventIdx, removalEventIdx;
      pTimelineMgr->GetTempSupportEvents(m_ID,&erectionEventIdx,&removalEventIdx);

      if ( erectionEventIdx != INVALID_INDEX )
      {
         pTimelineMgr->GetEventByIndex(erectionEventIdx)->GetErectPiersActivity().RemoveTempSupport(m_ID);
      }

      if ( removalEventIdx != INVALID_INDEX )
      {
         pTimelineMgr->GetEventByIndex(removalEventIdx)->GetRemoveTempSupportsActivity().RemoveTempSupport(m_ID);
      }
   }
}

CTemporarySupportData& CTemporarySupportData::operator= (const CTemporarySupportData& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

void CTemporarySupportData::CopyTemporarySupportData(const CTemporarySupportData* pTS)
{
   MakeCopy(*pTS,true/*copy only data*/);
}

bool CTemporarySupportData::operator==(const CTemporarySupportData& rOther) const
{
   if ( m_SupportType != rOther.m_SupportType )
   {
      return false;
   }

   if ( m_ConnectionType != rOther.m_ConnectionType )
   {
      return false;
   }

   if ( !IsEqual(m_Station,rOther.m_Station) )
   {
      return false;
   }

   if ( m_strOrientation != rOther.m_strOrientation )
   {
      return false;
   }

   if ( !IsEqual(m_GirderEndDistance,rOther.m_GirderEndDistance) )
   {
      return false;
   }

   if ( m_EndDistanceMeasurementType != rOther.m_EndDistanceMeasurementType )
   {
      return false;
   }

   if ( !IsEqual( m_GirderBearingOffset, rOther.m_GirderBearingOffset) )
   {
      return false;
   }
   
   if ( m_BearingOffsetMeasurementType != rOther.m_BearingOffsetMeasurementType )
   {
      return false;
   }

   if ( HasElevationAdjustment() && !IsEqual(m_ElevationAdjustment,rOther.m_ElevationAdjustment) )
   {
      return false;
   }

   if ( m_Spacing != rOther.m_Spacing )
   {
      return false;
   }

   if ( m_pSpan && rOther.m_pSpan && m_pSpan->GetIndex() != rOther.m_pSpan->GetIndex() )
   {
      return false;
   }

   return true;
}

bool CTemporarySupportData::operator!=(const CTemporarySupportData& rOther) const
{
   return !operator==(rOther);
}

bool CTemporarySupportData::operator<(const CTemporarySupportData& rOther) const
{
   return m_Station < rOther.m_Station;
}

void CTemporarySupportData::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress,CBridgeDescription2* pBridgeDesc)
{
   try
   {
      WBFL::System::BeginRequiredUnit(pStrLoad, _T("TemporarySupportData"));

      Float64 version = pStrLoad->GetVersion();

      m_ID = WBFL::System::Read<IDType>(pStrLoad, _T("ID"));

      const auto strType = WBFL::System::Read<std::_tstring>(pStrLoad, _T("Type"));
      if ( strType == _T("ErectionTower") )
      {
         m_SupportType = pgsTypes::ErectionTower;
      }
      else if (strType == _T("StrongBack") )
      {
         m_SupportType = pgsTypes::StrongBack;
      }
      else
      {
         ATLASSERT(false);
      }

      const auto strConnectionType = WBFL::System::Read<std::_tstring>(pStrLoad, _T("ConnectionType"));
      if ( strConnectionType == _T("ClosurePour") )
      {
         m_ConnectionType = pgsTypes::tsctClosureJoint;
      }
      else if ( strConnectionType == _T("ContinuousSegment") )
      {
         m_ConnectionType = pgsTypes::tsctContinuousSegment;
      }
      else
      {
         ATLASSERT(false);
      }

#if defined _DEBUG
      if (m_SupportType == pgsTypes::StrongBack )
      {
         // can't be continuous if strong back
         ATLASSERT(m_ConnectionType != pgsTypes::tsctContinuousSegment);
      }
#endif

      m_Station = WBFL::System::Read<Float64>(pStrLoad, _T("Station"));

      m_strOrientation = WBFL::System::Read<std::_tstring>(pStrLoad, _T("Orientation"));

      m_GirderEndDistance = WBFL::System::Read<Float64>(pStrLoad, _T("GirderEndDistance"));

      m_EndDistanceMeasurementType = ConnectionLibraryEntry::EndDistanceMeasurementTypeFromString(WBFL::System::Read<std::_tstring>(pStrLoad, _T("EndDistanceMeasurementType")).c_str());

      m_GirderBearingOffset = WBFL::System::Read<Float64>(pStrLoad, _T("GirderBearingOffset"));

      m_BearingOffsetMeasurementType = ConnectionLibraryEntry::BearingOffsetMeasurementTypeFromString(WBFL::System::Read<std::_tstring>(pStrLoad, _T("BearingOffsetMeasurementType")).c_str());

      if (4 > version)
      {
         // support width removed in version 4
         (void)WBFL::System::Read<Float64>(pStrLoad, _T("SupportWidth"));
      }

      if (version==5 && ( m_SupportType == pgsTypes::StrongBack || (m_SupportType == pgsTypes::ErectionTower && m_ConnectionType == pgsTypes::tsctClosureJoint )))
      {
         // added in version 5, and removed in version 6
         m_PrivateSlabOffset[pgsTypes::Back] = WBFL::System::Read<Float64>(pStrLoad, _T("BackSlabOffset"));

         m_PrivateSlabOffset[pgsTypes::Ahead] = WBFL::System::Read<Float64>(pStrLoad, _T("AheadSlabOffset"));
      }

      if ( 2 < version )
      {
         // conditional changed in version 5 from erection tower to HasElevationAdjustment()
         if ( (version < 5 && m_SupportType == pgsTypes::ErectionTower) || (4 < version && HasElevationAdjustment()) )
         {
            m_ElevationAdjustment = WBFL::System::Read<Float64>(pStrLoad, _T("ElevationAdjustment"));
         }
      }

      if ( version < 2 )
      {
         if ( m_ConnectionType != pgsTypes::tsctContinuousSegment )
         {
            m_Spacing.Load(pStrLoad,pProgress);
         }
      }
      else
      {
         if ( m_ConnectionType != pgsTypes::tsctContinuousSegment && !::IsBridgeSpacing(pBridgeDesc->GetGirderSpacingType()) )
         {
            m_Spacing.Load(pStrLoad,pProgress);
         }
      }

      pStrLoad->EndUnit();
   }
   catch(...)
   {
      THROW_LOAD(InvalidFileFormat,pStrLoad);
   }
}

void CTemporarySupportData::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("TemporarySupportData"),6.0);
   pStrSave->Property(_T("ID"), m_ID);
   switch( m_SupportType )

   {
   case pgsTypes::ErectionTower:
      pStrSave->Property(_T("Type"), _T("ErectionTower"));
      break;

   case pgsTypes::StrongBack:
      pStrSave->Property(_T("Type"), _T("StrongBack"));
      break;

   default:
      ATLASSERT(false);
   }

   switch( m_ConnectionType )
   {
   case pgsTypes::tsctClosureJoint:
      pStrSave->Property(_T("ConnectionType"), _T("ClosurePour"));
      break;

   case pgsTypes::tsctContinuousSegment:
      pStrSave->Property(_T("ConnectionType"), _T("ContinuousSegment"));
      break;

   default:
      ATLASSERT(false);
   }

   pStrSave->Property(_T("Station"), m_Station);
   pStrSave->Property(_T("Orientation"), m_strOrientation.c_str());
   pStrSave->Property(_T("GirderEndDistance"), m_GirderEndDistance);
   pStrSave->Property(_T("EndDistanceMeasurementType"), ConnectionLibraryEntry::StringForEndDistanceMeasurementType(m_EndDistanceMeasurementType).c_str());
   pStrSave->Property(_T("GirderBearingOffset"), m_GirderBearingOffset);
   pStrSave->Property(_T("BearingOffsetMeasurementType"), ConnectionLibraryEntry::StringForBearingOffsetMeasurementType(m_BearingOffsetMeasurementType).c_str());
   
   // added in version 5, and removed in version 6
   //if (HasSlabOffset())
   //{
   //   pStrSave->Property(_T("BackSlabOffset"), m_SlabOffset[pgsTypes::Back]);
   //   pStrSave->Property(_T("AheadSlabOffset"), m_SlabOffset[pgsTypes::Ahead]);
   //}

   // added in version 3, changed conditional in version 5
   //if ( m_SupportType == pgsTypes::ErectionTower )
   if (HasElevationAdjustment())
   {
      pStrSave->Property(_T("ElevationAdjustment"), m_ElevationAdjustment);
   }


   // add check for IsBridgeSpacing in version 2
   if ( m_ConnectionType != pgsTypes::tsctContinuousSegment && !::IsBridgeSpacing(m_pSpan->GetBridgeDescription()->GetGirderSpacingType()))
   {
      m_Spacing.Save(pStrSave,pProgress);
   }

   pStrSave->EndUnit();
}

void CTemporarySupportData::MakeCopy(const CTemporarySupportData& rOther,bool bCopyDataOnly)
{
   if ( !bCopyDataOnly )
   {
      m_Index = rOther.m_Index;
      m_ID    = rOther.m_ID;
   }

   m_SupportType                  = rOther.m_SupportType;
   m_ConnectionType               = rOther.m_ConnectionType;

   m_Station                      = rOther.m_Station;
   m_strOrientation               = rOther.m_strOrientation;

   m_GirderEndDistance            = rOther.m_GirderEndDistance;
   m_GirderBearingOffset          = rOther.m_GirderBearingOffset;
   m_EndDistanceMeasurementType   = rOther.m_EndDistanceMeasurementType;
   m_BearingOffsetMeasurementType = rOther.m_BearingOffsetMeasurementType;

   m_ElevationAdjustment = rOther.m_ElevationAdjustment;

   m_Spacing                      = rOther.m_Spacing;
   m_Spacing.SetTemporarySupport(this);

   PGS_ASSERT_VALID;
}

void CTemporarySupportData::MakeAssignment(const CTemporarySupportData& rOther)
{
   MakeCopy( rOther, false/*copy everything*/ );
}

void CTemporarySupportData::SetSupportType(pgsTypes::TemporarySupportType type)
{
   m_SupportType = type;
}

pgsTypes::TemporarySupportType CTemporarySupportData::GetSupportType() const
{
   return m_SupportType;
}

void CTemporarySupportData::SetConnectionType(pgsTypes::TempSupportSegmentConnectionType newType,EventIndexType castClosureJointEvent)
{
   if ( m_ConnectionType == newType )
   {
      return; // nothing changed;
   }

   CBridgeDescription2* pBridgeDesc = m_pSpan->GetBridgeDescription();
   if ( newType == pgsTypes::tsctContinuousSegment )
   {
      // before the closure joints go away, remove their casting event from the timeline
      // manager
      CClosureJointData* pClosure = GetClosureJoint(0);
      if ( pClosure )
      {
         CTimelineManager* pTimelineMgr = pBridgeDesc->GetTimelineManager();
         EventIndexType eventIdx = pTimelineMgr->GetCastClosureJointEventIndex(pClosure);
         pTimelineMgr->GetEventByIndex(eventIdx)->GetCastClosureJointActivity().RemoveTempSupport(GetID());
      }

      // connection has changed from closure joint to continuous segments... join segments
      CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(m_pSpan);
      GirderIndexType nGirders = pGroup->GetGirderCount();
      for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
      {
         CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
         pGirder->JoinSegmentsAtTemporarySupport(m_Index);
      }

      m_ConnectionType = newType; // this must be done last for this case
   }
   else if ( newType == pgsTypes::tsctClosureJoint )
   {
      // connection has changed from continuous to closure joint... split at this temporary support
      CGirderGroupData* pGroup = pBridgeDesc->GetGirderGroup(m_pSpan);
      GirderIndexType nGirders = pGroup->GetGirderCount();
      for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
      {
         CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
         pGirder->SplitSegmentsAtTemporarySupport(m_Index);
      }

      m_ConnectionType = newType; // this must be done here for this case

      // add the closure joint casting events to the timeline manager.
      CClosureJointData* pClosure = GetClosureJoint(0);
      ClosureIDType closureID = pClosure->GetID();
      CTimelineManager* pTimelineMgr = pBridgeDesc->GetTimelineManager();
      pTimelineMgr->SetCastClosureJointEventByIndex(closureID,castClosureJointEvent);

      m_Spacing.SetGirderCount(nGirders);
   }
}

pgsTypes::TempSupportSegmentConnectionType CTemporarySupportData::GetConnectionType() const
{
   return m_ConnectionType;
}

void CTemporarySupportData::SetID(SupportIDType id)
{
   m_ID = id;
}

SupportIDType CTemporarySupportData::GetID() const
{
   return m_ID;
}

void CTemporarySupportData::SetIndex(SupportIndexType idx)
{
   m_Index = idx;
}

SupportIndexType CTemporarySupportData::GetIndex() const
{
   return m_Index;
}

void CTemporarySupportData::SetStation(Float64 station)
{
   m_Station = station;
}

Float64 CTemporarySupportData::GetStation() const
{
   return m_Station;
}

LPCTSTR CTemporarySupportData::GetOrientation() const
{
   return m_strOrientation.c_str();
}

void CTemporarySupportData::SetOrientation(LPCTSTR strOrientation)
{
   m_strOrientation = strOrientation;
}

void CTemporarySupportData::SetSpan(CSpanData2* pSpan)
{
   m_pSpan = pSpan;
   PGS_ASSERT_VALID;
}

CSpanData2* CTemporarySupportData::GetSpan()
{
   return m_pSpan;
}

const CSpanData2* CTemporarySupportData::GetSpan() const
{
   return m_pSpan;
}

CClosureJointData* CTemporarySupportData::GetClosureJoint(GirderIndexType gdrIdx)
{
   if ( m_ConnectionType == pgsTypes::tsctContinuousSegment )
   {
      return nullptr;
   }

   CGirderGroupData* pGroup = m_pSpan->GetBridgeDescription()->GetGirderGroup(m_pSpan);
   CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
   SegmentIndexType nSegments = pGirder->GetSegmentCount();
   for ( SegmentIndexType segIdx = 0; segIdx < nSegments-1; segIdx++ )
   {
      // NOTE: nSegments-1 because there is one less closure than segments
      // no need to check the right end of the last segment as there isn't a closure there)
      CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
      CClosureJointData* pClosure = pSegment->GetClosureJoint(pgsTypes::metEnd);
      if ( pClosure->GetTemporarySupport() == this )
      {
         return pClosure;
      }
   }

   return nullptr;
}

const CClosureJointData* CTemporarySupportData::GetClosureJoint(GirderIndexType gdrIdx) const
{
   if ( m_ConnectionType == pgsTypes::tsctContinuousSegment )
   {
      return nullptr;
   }

   const CGirderGroupData* pGroup = m_pSpan->GetBridgeDescription()->GetGirderGroup(m_pSpan);
   const CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
   SegmentIndexType nSegments = pGirder->GetSegmentCount();
   for ( SegmentIndexType segIdx = 0; segIdx < nSegments-1; segIdx++ )
   {
      // NOTE: nSegments-1 because there is one less closure than segments
      // no need to check the right end of the last segment as there isn't a closure there)
      const CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
      const CClosureJointData* pClosure = pSegment->GetClosureJoint(pgsTypes::metEnd);
      if ( pClosure->GetTemporarySupport() == this )
      {
         return pClosure;
      }
   }

   return nullptr;
}

CBridgeDescription2* CTemporarySupportData::GetBridgeDescription()
{
   return m_pSpan ? m_pSpan->GetBridgeDescription() : nullptr;
}

const CBridgeDescription2* CTemporarySupportData::GetBridgeDescription() const
{
   return m_pSpan ? m_pSpan->GetBridgeDescription() : nullptr;
}

void CTemporarySupportData::SetGirderEndDistance(Float64 endDist, ConnectionLibraryEntry::EndDistanceMeasurementType measure)
{
   m_GirderEndDistance          = endDist;
   m_EndDistanceMeasurementType = measure;
}

std::pair<Float64, ConnectionLibraryEntry::EndDistanceMeasurementType> CTemporarySupportData::GetGirderEndDistance() const
{
   return { m_GirderEndDistance, m_EndDistanceMeasurementType };
}

void CTemporarySupportData::SetBearingOffset(Float64 offset, ConnectionLibraryEntry::BearingOffsetMeasurementType measure)
{
   m_GirderBearingOffset          = offset;
   m_BearingOffsetMeasurementType = measure;
}

std::pair<Float64, ConnectionLibraryEntry::BearingOffsetMeasurementType> CTemporarySupportData::GetBearingOffset() const
{
   return { m_GirderBearingOffset, m_BearingOffsetMeasurementType };
}

void CTemporarySupportData::GetSlabOffsetPrivate(Float64* pBackSlabOffset, Float64* pAheadSlabOffset) const
{
   // Assert on old condition in a removed function called HasSlabOffset()
   ATLASSERT((m_SupportType == pgsTypes::StrongBack || (m_SupportType == pgsTypes::ErectionTower && m_ConnectionType == pgsTypes::tsctClosureJoint)));
   *pBackSlabOffset = m_PrivateSlabOffset[pgsTypes::Back];
   *pAheadSlabOffset = m_PrivateSlabOffset[pgsTypes::Ahead];
}

bool CTemporarySupportData::HasElevationAdjustment() const
{
   // elevation adjustments go hand in hand with slab offsets
   // this needs beefing up
   return m_SupportType == pgsTypes::StrongBack || (m_SupportType == pgsTypes::ErectionTower && m_ConnectionType == pgsTypes::tsctClosureJoint);
}

void CTemporarySupportData::SetElevationAdjustment(Float64 elevAdj)
{
   m_ElevationAdjustment = elevAdj;
}

Float64 CTemporarySupportData::GetElevationAdjustment() const
{
   return m_ElevationAdjustment;
}

bool CTemporarySupportData::HasSpacing() const
{
   // there is only spacing at a temporary support when the segment connection type has a closure joint
   return (m_ConnectionType == pgsTypes::tsctClosureJoint ? true : false);
}

void CTemporarySupportData::SetSegmentSpacing(const CGirderSpacing2& spacing)
{
   //ATLASSERT( m_ConnectionType != pgsTypes::tsctContinuousSegment );
   // this is just a warning... spacing doesn't make sense in if the connection is continuous
   // spacing is ignored if this assert fires

   m_Spacing = spacing;
}

CGirderSpacing2* CTemporarySupportData::GetSegmentSpacing()
{
   //ATLASSERT( m_ConnectionType != pgsTypes::tsctContinuousSegment );
   // this is just a warning... spacing doesn't make sense in if the connection is continuous
   // spacing is ignored if this assert fires

   return &m_Spacing;
}

const CGirderSpacing2* CTemporarySupportData::GetSegmentSpacing() const
{
   //ATLASSERT( m_ConnectionType != pgsTypes::tsctContinuousSegment );
   // this is just a warning... spacing doesn't make sense in if the connection is continuous
   // spacing is ignored if this assert fires

   return &m_Spacing;
}

LPCTSTR CTemporarySupportData::AsString(pgsTypes::TemporarySupportType type)
{
   if ( type == pgsTypes::ErectionTower )
   {
      return _T("Erection Tower");
   }
   else
   {
      return _T("Strong Back");
   }
}

LPCTSTR CTemporarySupportData::AsString(pgsTypes::TempSupportSegmentConnectionType type)
{
   if ( type == pgsTypes::tsctClosureJoint )
   {
      return _T("Closure Joint");
   }
   else
   {
      return _T("Continuous Segment");
   }
}

#if defined _DEBUG
void CTemporarySupportData::AssertValid()
{
   if ( m_pSpan )
   {
      ATLASSERT(m_pSpan->GetPrevPier()->GetStation() <= m_Station && m_Station <= m_pSpan->GetNextPier()->GetStation());
      const CBridgeDescription2* pBridge = m_pSpan->GetBridgeDescription();
      ATLASSERT(pBridge->IsOnBridge(m_Station));
   }
}
#endif // _DEBUG
