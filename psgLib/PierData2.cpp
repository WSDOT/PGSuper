///////////////////////////////////////////////////////////////////////
// ConnectionLibraryEntryuper - Prestressed Girder SUPERstructure Design and Analysis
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

#include <PsgLib/SpanData2.h>
#include <PsgLib/BridgeDescription2.h>
#include <PsgLib/GirderSpacing2.h>
#include <PsgLib/ClosureJointData.h>
#include <PsgLib/Helpers.h>

#include "PierData.h"

#include <Units\Convert.h>
#include <StdIo.h>
#include <StrData.cpp>
#include <CoordGeom/CoordGeom.h>

#include <IFace\Project.h>


// maybe not here, but somewhere... these parameters are needed so compute the column
// height if it is input by bottom elevation

/****************************************************************************
CLASS
   CPierData2
****************************************************************************/

CPierData2::CPierData2()
{
   m_PierIdx = INVALID_INDEX;
   m_PierID  = INVALID_INDEX;

   m_pPrevSpan = nullptr;
   m_pNextSpan = nullptr;

   m_pBridgeDesc = nullptr;

   m_Station     = 0.0;
   Orientation = Normal;
   Angle       = 0.0;

   m_BoundaryConditionType = pgsTypes::bctHinge;
   m_SegmentConnectionType = pgsTypes::psctContinuousSegment;

   m_strOrientation = _T("Normal");

   m_PierModelType = pgsTypes::pmtIdealized;
   m_PierLayoutType = pgsTypes::pltCommon;

   m_Concrete.bHasInitial = false;
   m_Concrete.Fc = WBFL::Units::ConvertToSysUnits(4,WBFL::Units::Measure::KSI);
   m_Concrete.StrengthDensity = WBFL::Units::ConvertToSysUnits(0.145, WBFL::Units::Measure::KipPerFeet3); // plan concrete LRFD Table 3.5.1-1
   m_Concrete.WeightDensity = WBFL::Units::ConvertToSysUnits(0.155, WBFL::Units::Measure::KipPerFeet3); // 10 kcf allowance for reinforcement (BDM Ch 3).

   m_RefColumnIdx = 0;
   m_TransverseOffset = 0;
   m_TransverseOffsetMeasurement = pgsTypes::omtAlignment;
   m_XBeamHeight[pgsTypes::stLeft]  = WBFL::Units::ConvertToSysUnits(5,WBFL::Units::Measure::Feet);
   m_XBeamHeight[pgsTypes::stRight] = WBFL::Units::ConvertToSysUnits(5,WBFL::Units::Measure::Feet);
   m_XBeamTaperHeight[pgsTypes::stLeft]  = 0;
   m_XBeamTaperHeight[pgsTypes::stRight] = 0;
   m_XBeamTaperLength[pgsTypes::stLeft]  = 0;
   m_XBeamTaperLength[pgsTypes::stRight] = 0;
   m_XBeamEndSlopeOffset[pgsTypes::stLeft] = 0;
   m_XBeamEndSlopeOffset[pgsTypes::stRight] = 0;
   m_XBeamOverhang[pgsTypes::stLeft]  = WBFL::Units::ConvertToSysUnits(10,WBFL::Units::Measure::Feet);
   m_XBeamOverhang[pgsTypes::stRight] = WBFL::Units::ConvertToSysUnits(10,WBFL::Units::Measure::Feet);
   m_XBeamOverhangRadius[pgsTypes::stLeft]  = WBFL::Units::ConvertToSysUnits(10,WBFL::Units::Measure::Feet);
   m_XBeamOverhangRadius[pgsTypes::stRight] = WBFL::Units::ConvertToSysUnits(10,WBFL::Units::Measure::Feet);
   m_XBeamWidth = WBFL::Units::ConvertToSysUnits(5,WBFL::Units::Measure::Feet);

   m_ColumnFixity = pgsTypes::cftFixed;
   CColumnData defaultColumn(this);
   m_Columns.push_back(defaultColumn);

   Float64 defaultScallopDepth = WBFL::Units::ConvertToSysUnits(5.0, WBFL::Units::Measure::Feet);
   m_ScallopDepths.push_back(defaultScallopDepth);


   for ( int i = 0; i < 2; i++ )
   {
      m_GirderEndDistance[i]            = WBFL::Units::ConvertToSysUnits(6.0,WBFL::Units::Measure::Inch);
      m_EndDistanceMeasurementType[i]   = ConnectionLibraryEntry::EndDistanceMeasurementType::FromBearingNormalToPier;

      m_GirderBearingOffset[i]          = WBFL::Units::ConvertToSysUnits(1.0,WBFL::Units::Measure::Feet);
      m_BearingOffsetMeasurementType[i] = ConnectionLibraryEntry::BearingOffsetMeasurementType::NormalToPier;

      m_DiaphragmHeight[i] = 0;
      m_DiaphragmWidth[i] = 0;
      m_DiaphragmLoadType[i] = ConnectionLibraryEntry::DiaphragmLoadType::DontApply;
      m_DiaphragmLoadLocation[i] = 0;
   }

   m_GirderSpacing[pgsTypes::Back].SetPier(this);
   m_GirderSpacing[pgsTypes::Ahead].SetPier(this);

   m_bDistributionFactorsFromOlderVersion = false;
}

CPierData2::CPierData2(const CPierData2& rOther)
{
   m_PierIdx = INVALID_INDEX;
   m_PierID  = INVALID_INDEX;

   m_pPrevSpan = nullptr;
   m_pNextSpan = nullptr;

   m_pBridgeDesc = nullptr;

   m_Station   = 0.0;
   Orientation = Normal;
   Angle       = 0.0;
   
   m_strOrientation = _T("Normal");

   m_GirderSpacing[pgsTypes::Back].SetPier(this);
   m_GirderSpacing[pgsTypes::Ahead].SetPier(this);

   MakeCopy(rOther,true /*copy data only*/);

   m_SegmentConnectionType = pgsTypes::psctContinuousSegment; // this must be continuous segment. this is assumed through the system for new piers. MakeCopy copied rOther's value so make it correct here!
}

CPierData2::~CPierData2()
{
   RemoveFromTimeline();
}

void CPierData2::RemoveFromTimeline()
{
   if ( m_pBridgeDesc )
   {
      CTimelineManager* pTimelineMgr = m_pBridgeDesc->GetTimelineManager();
      EventIndexType erectPierEventIdx = pTimelineMgr->GetPierErectionEventIndex(m_PierID);
      if ( erectPierEventIdx != INVALID_INDEX )
      {
         CTimelineEvent* pTimelineEvent = pTimelineMgr->GetEventByIndex(erectPierEventIdx);
         pTimelineEvent->GetErectPiersActivity().RemovePier(m_PierID);
      }
   }
}

CPierData2& CPierData2::operator= (const CPierData2& rOther)
{
   if( this != &rOther )
   {
      MakeAssignment(rOther);
   }

   return *this;
}

void CPierData2::CopyPierData(const CPierData2* pPier)
{
   MakeCopy(*pPier,true /* copy data only*/);
}

bool CPierData2::operator==(const CPierData2& rOther) const
{
   if ( m_PierIdx != rOther.m_PierIdx )
   {
      return false;
   }

   if ( m_PierID != rOther.m_PierID )
   {
      return false;
   }

   if ( m_Station != rOther.m_Station )
   {
      return false;
   }

   if ( m_strOrientation != rOther.m_strOrientation )
   {
      return false;
   }

   if ( m_BoundaryConditionType != rOther.m_BoundaryConditionType )
   {
      return false;
   }

   if (m_pBridgeDesc && m_pBridgeDesc->GetSlabOffsetType() == pgsTypes::sotBearingLine && HasSlabOffset())
   {
      if (!IsEqual(GetSlabOffset(pgsTypes::Back), rOther.GetSlabOffset(pgsTypes::Back)) || !IsEqual(GetSlabOffset(pgsTypes::Ahead), rOther.GetSlabOffset(pgsTypes::Ahead)))
      {
         return false;
      }
   }

   if ( IsInteriorPier() )
   {
      if ( m_SegmentConnectionType != rOther.m_SegmentConnectionType )
      {
         return false;
      }
   }

   if ( m_PierModelType != rOther.m_PierModelType )
   {
      return false;
   }
   
   if ( m_PierModelType == pgsTypes::pmtPhysical )
   {
       if (m_PierLayoutType != rOther.m_PierLayoutType)
       {
           return false;
       }

      if ( m_RefColumnIdx != rOther.m_RefColumnIdx )
      {
         return false;
      }

      if ( !IsEqual(m_TransverseOffset,rOther.m_TransverseOffset) )
      {
         return false;
      }

      if ( m_TransverseOffsetMeasurement != rOther.m_TransverseOffsetMeasurement )
      {
         return false;
      }

      if ( m_ColumnFixity != rOther.m_ColumnFixity )
      {
         return false;
      }

      if ( m_ColumnSpacing != rOther.m_ColumnSpacing )
      {
         return false;
      }

      if ( m_Columns != rOther.m_Columns )
      {
         return false;
      }

      if ( m_ScallopDepths != rOther.m_ScallopDepths )
      {
         return false;
      }

      if ( m_ScallopRadii != rOther.m_ScallopRadii )
      {
         return false;
      }

      if ( m_PierPoints != rOther.m_PierPoints )
      {
         return false;
      }
   }

   // Must update mutable bearing data before comparison
   this->ProtectBearingData();
   rOther.ProtectBearingData();

   for ( int i = 0; i < 2; i++ )
   {
      if ( m_PierModelType == pgsTypes::pmtPhysical )
      {

          if (m_PierLayoutType == pgsTypes::pltCommon)
          {
              pgsTypes::SideType side = (pgsTypes::SideType)i;

              if (!IsEqual(m_XBeamHeight[side], rOther.m_XBeamHeight[side]))
              {
                  return false;
              }

              if (!IsEqual(m_XBeamTaperHeight[side], rOther.m_XBeamTaperHeight[side]))
              {
                  return false;
              }

              if (!IsEqual(m_XBeamTaperLength[side], rOther.m_XBeamTaperLength[side]))
              {
                  return false;
              }

              if (!IsEqual(m_XBeamEndSlopeOffset[side], rOther.m_XBeamEndSlopeOffset[side]))
              {
                  return false;
              }

              if (!IsEqual(m_XBeamOverhang[side], rOther.m_XBeamOverhang[side]))
              {
                  return false;
              }
              if (!IsEqual(m_XBeamOverhangRadius[side], rOther.m_XBeamOverhangRadius[side]))
              {
                  return false;
              }
          }
          else
          {
              if (!IsEqual(m_XBeamHeight[pgsTypes::stLeft], rOther.m_XBeamHeight[pgsTypes::stLeft]))
              {
                  return false;
              }
              if (!IsEqual(m_XBeamTaperHeight[pgsTypes::stLeft], rOther.m_XBeamTaperHeight[pgsTypes::stLeft]))
              {
                  return false;
              }
              if (!IsEqual(m_XBeamTaperLength[pgsTypes::stLeft], rOther.m_XBeamTaperLength[pgsTypes::stLeft]))
              {
                  return false;
              }
              if (!IsEqual(m_XBeamEndSlopeOffset[pgsTypes::stLeft], rOther.m_XBeamEndSlopeOffset[pgsTypes::stLeft]))
              {
                  return false;
              }
              if (!IsEqual(m_XBeamOverhang[pgsTypes::stLeft], rOther.m_XBeamOverhang[pgsTypes::stLeft]))
              {
                  return false;
              }
              if (!IsEqual(m_XBeamOverhangRadius[pgsTypes::stLeft], rOther.m_XBeamOverhangRadius[pgsTypes::stLeft]))
              {
                  return false;
              }
          }
      }

      if ( m_Concrete != rOther.m_Concrete )
      {
         return false;
      }

      if ( !IsEqual(m_XBeamWidth,rOther.m_XBeamWidth) )
      {
         return false;
      }

      pgsTypes::PierFaceType face = (pgsTypes::PierFaceType)i;

      if ( !IsEqual(m_GirderEndDistance[face], rOther.m_GirderEndDistance[face]) )
      {
         return false;
      }

      if ( m_EndDistanceMeasurementType[face] != rOther.m_EndDistanceMeasurementType[face] )
      {
         return false;
      }

      if ( !IsEqual(m_GirderBearingOffset[face], rOther.m_GirderBearingOffset[face]) )
      {
         return false;
      }

      if ( m_BearingOffsetMeasurementType[face] != rOther.m_BearingOffsetMeasurementType[face] )
      {
         return false;
      }

      if (m_pBridgeDesc->GetBearingType() != pgsTypes::brtBridge)
      {
         if (m_BearingData[face] != rOther.m_BearingData[face])
         {
            return false;
         }
      }

      if ( !IsEqual(m_DiaphragmHeight[face], rOther.m_DiaphragmHeight[face]) )
      {
         return false;
      }
      
      if ( !IsEqual(m_DiaphragmWidth[face], rOther.m_DiaphragmWidth[face]) )
      {
         return false;
      }

      if ( m_DiaphragmLoadType[face] != rOther.m_DiaphragmLoadType[face] )
      {
         return false;
      }

      if ( !IsEqual(m_DiaphragmLoadLocation[face], rOther.m_DiaphragmLoadLocation[face]) )
      {
         return false;
      }
   }

   if ( m_pBridgeDesc->GetDistributionFactorMethod() == pgsTypes::DirectlyInput )
   {
      if (m_LLDFs != rOther.m_LLDFs)
      {
         return false;
      }
   }

   if ( !::IsBridgeSpacing(m_pBridgeDesc->GetGirderSpacingType()) )
   {
      if ( IsBoundaryPier() )
      {
         if ( m_pPrevSpan )
         {
            if ( m_GirderSpacing[pgsTypes::Back] != rOther.m_GirderSpacing[pgsTypes::Back] )
            {
               return false;
            }
         }

         if ( m_pNextSpan )
         {
            if ( m_GirderSpacing[pgsTypes::Ahead] != rOther.m_GirderSpacing[pgsTypes::Ahead] )
            {
               return false;
            }
         }
      }
      else if (m_SegmentConnectionType == pgsTypes::psctContinousClosureJoint || m_SegmentConnectionType == pgsTypes::psctIntegralClosureJoint)
      {
         if ( m_GirderSpacing[pgsTypes::Back] != rOther.m_GirderSpacing[pgsTypes::Back] )
         {
            return false;
         }
      }
   }

   return true;
}

bool CPierData2::operator!=(const CPierData2& rOther) const
{
   return !operator==(rOther);
}

LPCTSTR CPierData2::AsString(pgsTypes::BoundaryConditionType type,bool bNoDeck)
{
   switch(type)
   { 
   case pgsTypes::bctHinge:
      return _T("Hinge");

   case pgsTypes::bctRoller:
      return _T("Roller");

   case pgsTypes::bctContinuousAfterDeck:
      if ( bNoDeck )
         return _T("Continuous");
      else
         return _T("Continuous after deck placement");

   case pgsTypes::bctContinuousBeforeDeck:
      ATLASSERT(bNoDeck == false); // "before deck" not valid for no deck types
      return _T("Continuous before deck placement");

   case pgsTypes::bctIntegralAfterDeck:
      if ( bNoDeck )
         return _T("Integral");
      else
         return _T("Integral after deck placement");

   case pgsTypes::bctIntegralBeforeDeck:
      ATLASSERT(bNoDeck == false); // "before deck" not valid for no deck types
      return _T("Integral before deck placement");

   case pgsTypes::bctIntegralAfterDeckHingeBack:
      if ( bNoDeck )
         return _T("Hinged on back side; Integral on ahead side");
      else
         return _T("Hinged on back side; Integral on ahead side after deck placement");

   case pgsTypes::bctIntegralBeforeDeckHingeBack:
      ATLASSERT(bNoDeck == false); // "before deck" not valid for no deck types
      return _T("Hinged on back side; Integral on ahead side before deck placement");

   case pgsTypes::bctIntegralAfterDeckHingeAhead:
      if ( bNoDeck )
         return _T("Integral on back side; Hinged on ahead side");
      else
         return _T("Integral on back side after deck placement; Hinged on ahead side");

   case pgsTypes::bctIntegralBeforeDeckHingeAhead:
      ATLASSERT(bNoDeck == false); // "before deck" not valid for no deck types
      return _T("Integral on back side before deck placement; Hinged on ahead side");
   
   default:
      ATLASSERT(false);

   };

   return _T("");
}

LPCTSTR CPierData2::AsString(pgsTypes::PierSegmentConnectionType type)
{
   switch(type)
   { 
   case pgsTypes::psctContinousClosureJoint:
      return _T("Continuous Segments w/ Closure Joint");

   case pgsTypes::psctIntegralClosureJoint:
      return _T("Integral Segment w/ Closure Joint");

   case pgsTypes::psctContinuousSegment:
      return _T("Continuous Segment");

   case pgsTypes::psctIntegralSegment:
      return _T("Integral Segment");
   
   default:
      ATLASSERT(false);

   };

   return _T("");
}

void CPierData2::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   // Make sure outside changes to the bridge haven't made our data out of sync
   ProtectBearingData();
   pStrSave->BeginUnit(_T("PierDataDetails"),22.0);
   
   pStrSave->Property(_T("ID"), m_PierID);

   pStrSave->Property(_T("Station"), m_Station);
   pStrSave->Property(_T("Orientation"), m_strOrientation.c_str());
   pStrSave->Property(_T("IsBoundaryPier"), IsBoundaryPier()); // added in version 11

   pStrSave->Property(_T("PierConnectionType"), m_BoundaryConditionType); // changed from left and right to a single value in version 7
   if ( IsInteriorPier() )
   {
      pStrSave->Property(_T("SegmentConnectionType"), m_SegmentConnectionType);
   }

   // added in version 13, removed in version 20
   //if ( m_bHasCantilever )
   //{
   //   pStrSave->Property(_T("CantileverLength"), m_CantileverLength);
   //}

   // added in version 19
   pStrSave->Property(_T("BackSlabOffset"), m_SlabOffset[pgsTypes::Back]);
   pStrSave->Property(_T("AheadSlabOffset"), m_SlabOffset[pgsTypes::Ahead]);

   pStrSave->Property(_T("PierModelType"), m_PierModelType);
   if ( m_PierModelType == pgsTypes::pmtPhysical )
   {
      //pStrSave->Property(_T("Ec"), m_Ec); // removed in version 15
      m_Concrete.Save(pStrSave,pProgress); // added in version 15

      pStrSave->Property(_T("PierLayoutType"), m_PierLayoutType); //added in verion 23
      pStrSave->Property(_T("RefColumnIndex"), m_RefColumnIdx);
      pStrSave->Property(_T("TransverseOffset"), m_TransverseOffset);
      pStrSave->Property(_T("TransverseOffsetMeasurement"), m_TransverseOffsetMeasurement);
      pStrSave->Property(_T("XBeamHeight_Left"), m_XBeamHeight[pgsTypes::stLeft]);
      pStrSave->Property(_T("XBeamHeight_Right"), m_XBeamHeight[pgsTypes::stRight]);
      pStrSave->Property(_T("XBeamTaperHeight_Left"), m_XBeamTaperHeight[pgsTypes::stLeft]);
      pStrSave->Property(_T("XBeamTaperHeight_Right"), m_XBeamTaperHeight[pgsTypes::stRight]);
      pStrSave->Property(_T("XBeamTaperLength_Left"), m_XBeamTaperLength[pgsTypes::stLeft]);
      pStrSave->Property(_T("XBeamTaperLength_Right"), m_XBeamTaperLength[pgsTypes::stRight]);
      pStrSave->Property(_T("XBeamEndSlopeOffset_Left"), m_XBeamEndSlopeOffset[pgsTypes::stLeft]); // added version 17
      pStrSave->Property(_T("XBeamEndSlopeOffset_Right"), m_XBeamEndSlopeOffset[pgsTypes::stRight]); // added version 17
      pStrSave->Property(_T("XBeamOverhang_Left"), m_XBeamOverhang[pgsTypes::stLeft]);
      pStrSave->Property(_T("XBeamOverhang_Right"), m_XBeamOverhang[pgsTypes::stRight]);
      pStrSave->Property(_T("XBeamWidth"), m_XBeamWidth);
      pStrSave->Property(_T("XBeamOverhangRadius_Left"), m_XBeamOverhangRadius[pgsTypes::stLeft]);  // added in version 22
      pStrSave->Property(_T("XBeamOverhangRadius_Right"), m_XBeamOverhangRadius[pgsTypes::stRight]);  // added in version 22

      pStrSave->Property(_T("PierPointCount"), m_PierPoints.size());  // added in version 22
      std::vector<CPierPointData>::iterator ppIterBegin = m_PierPoints.begin();
      std::vector<CPierPointData>::iterator ppIter = ppIterBegin;
      std::vector<CPierPointData>::iterator ppIterEnd = m_PierPoints.end();
      for (; ppIter != ppIterEnd; ppIter++)
      {
          CPierPointData& pierPointData = *ppIter;
          pierPointData.Save(pStrSave, pProgress);
      }

      pStrSave->Property(_T("ColumnFixity"), m_ColumnFixity); // added version 16

      pStrSave->Property(_T("ColumnCount"), m_Columns.size());

      ATLASSERT(m_ScallopDepths.size() == m_Columns.size());
      ATLASSERT(m_ScallopRadii.size() == m_ColumnSpacing.size());

      for (ColumnIndexType colIdx = 0;
          colIdx < m_Columns.size(); colIdx++)
      {
          // Spacing and radius belong to the interval
          // preceding this column.
          if (colIdx > 0)
          {
              pStrSave->Property(_T("Spacing"), m_ColumnSpacing[colIdx - 1]);

              pStrSave->Property(_T("Radii"), m_ScallopRadii[colIdx - 1]);
          }

          // Every column has its own scallop depth.
          pStrSave->Property(_T("Depths"), m_ScallopDepths[colIdx]);

          m_Columns[colIdx].Save(pStrSave, pProgress);
      }

   }

   pStrSave->BeginUnit(_T("Back"),2.0);
   pStrSave->Property(_T("GirderEndDistance"), m_GirderEndDistance[pgsTypes::Back]);
   pStrSave->Property(_T("EndDistanceMeasurementType"), ConnectionLibraryEntry::StringForEndDistanceMeasurementType(m_EndDistanceMeasurementType[pgsTypes::Back]).c_str());
   pStrSave->Property(_T("GirderBearingOffset"), m_GirderBearingOffset[pgsTypes::Back]);
   pStrSave->Property(_T("BearingOffsetMeasurementType"), ConnectionLibraryEntry::StringForBearingOffsetMeasurementType(m_BearingOffsetMeasurementType[pgsTypes::Back]).c_str());

   if (m_pBridgeDesc->GetBearingType() != pgsTypes::brtBridge)
   {
      pStrSave->BeginUnit(_T("BearingDataVec"), 1.0);

      // if bearing data is by pier, only save first entry
      if (m_pBridgeDesc->GetBearingType() == pgsTypes::brtPier)
      {
         std::size_t cnt = m_BearingData[pgsTypes::Back].size();
         cnt = cnt > 0 ? 1 : 0;
         pStrSave->Property(_T("Count"), cnt);
         if (cnt > 0)
         {
            m_BearingData[pgsTypes::Back][0].Save(pStrSave, pProgress);
         }
      }
      else
      {
         pStrSave->Property(_T("Count"), m_BearingData[pgsTypes::Back].size());
         for (const auto& val : m_BearingData[pgsTypes::Back])
         {
            val.Save(pStrSave, pProgress);
         }
      }

      pStrSave->EndUnit();
   }

   if ( HasSpacing() )
   {
      m_GirderSpacing[pgsTypes::Back].Save(pStrSave,pProgress);
   }

   {
      pStrSave->BeginUnit(_T("Diaphragm"),1.0);
      pStrSave->Property(_T("DiaphragmWidth"), m_DiaphragmWidth[pgsTypes::Back]);
      pStrSave->Property(_T("DiaphragmHeight"), m_DiaphragmHeight[pgsTypes::Back]);

      if (m_DiaphragmLoadType[pgsTypes::Back] == ConnectionLibraryEntry::DiaphragmLoadType::ApplyAtBearingCenterline)
      {
         pStrSave->Property(_T("DiaphragmLoadType"), _T("ApplyAtBearingCenterline"));
      }
      else if (m_DiaphragmLoadType[pgsTypes::Back] == ConnectionLibraryEntry::DiaphragmLoadType::ApplyAtSpecifiedLocation)
      {
         pStrSave->Property(_T("DiaphragmLoadType"), _T("ApplyAtSpecifiedLocation"));
         pStrSave->Property(_T("DiaphragmLoadLocation"), m_DiaphragmLoadLocation[pgsTypes::Back]);
      }
      else if (m_DiaphragmLoadType[pgsTypes::Back] == ConnectionLibraryEntry::DiaphragmLoadType::DontApply)
      {
         pStrSave->Property(_T("DiaphragmLoadType"), _T("DontApply"));
      }
      else
      {
         ATLASSERT(false); // is there a new load type?
      }
      pStrSave->EndUnit(); // Diaphragm
   }
   pStrSave->EndUnit(); // Back

   pStrSave->BeginUnit(_T("Ahead"),2.0);
   pStrSave->Property(_T("GirderEndDistance"), m_GirderEndDistance[pgsTypes::Ahead]);
   pStrSave->Property(_T("EndDistanceMeasurementType"), ConnectionLibraryEntry::StringForEndDistanceMeasurementType(m_EndDistanceMeasurementType[pgsTypes::Ahead]).c_str());
   pStrSave->Property(_T("GirderBearingOffset"), m_GirderBearingOffset[pgsTypes::Ahead]);
   pStrSave->Property(_T("BearingOffsetMeasurementType"), ConnectionLibraryEntry::StringForBearingOffsetMeasurementType(m_BearingOffsetMeasurementType[pgsTypes::Ahead]).c_str());

   if (m_pBridgeDesc->GetBearingType() != pgsTypes::brtBridge)
   {
      pStrSave->BeginUnit(_T("BearingDataVec"), 1.0);

      // if bearing data is by pier, only save first entry
      if (m_pBridgeDesc->GetBearingType() == pgsTypes::brtPier)
      {
         std::size_t cnt = m_BearingData[pgsTypes::Ahead].size();
         cnt = cnt > 0 ? 1 : 0;
         pStrSave->Property(_T("Count"), cnt);
         if (cnt > 0)
         {
            m_BearingData[pgsTypes::Ahead][0].Save(pStrSave, pProgress);
         }
      }
      else
      {
         pStrSave->Property(_T("Count"), m_BearingData[pgsTypes::Ahead].size());
         for (const auto& val : m_BearingData[pgsTypes::Ahead])
         {
            val.Save(pStrSave, pProgress);
         }
      }

      pStrSave->EndUnit();
   }

   if ( HasSpacing() )
   {
      m_GirderSpacing[pgsTypes::Ahead].Save(pStrSave,pProgress);
   }

   {
      pStrSave->BeginUnit(_T("Diaphragm"),1.0);
      pStrSave->Property(_T("DiaphragmWidth"), m_DiaphragmWidth[pgsTypes::Ahead]);
      pStrSave->Property(_T("DiaphragmHeight"), m_DiaphragmHeight[pgsTypes::Ahead]);

      if (m_DiaphragmLoadType[pgsTypes::Ahead] == ConnectionLibraryEntry::DiaphragmLoadType::ApplyAtBearingCenterline)
      {
         pStrSave->Property(_T("DiaphragmLoadType"), _T("ApplyAtBearingCenterline"));
      }
      else if (m_DiaphragmLoadType[pgsTypes::Ahead] == ConnectionLibraryEntry::DiaphragmLoadType::ApplyAtSpecifiedLocation)
      {
         pStrSave->Property(_T("DiaphragmLoadType"), _T("ApplyAtSpecifiedLocation"));
         pStrSave->Property(_T("DiaphragmLoadLocation"), m_DiaphragmLoadLocation[pgsTypes::Ahead]);
      }
      else if (m_DiaphragmLoadType[pgsTypes::Ahead] == ConnectionLibraryEntry::DiaphragmLoadType::DontApply)
      {
         pStrSave->Property(_T("DiaphragmLoadType"), _T("DontApply"));
      }
      else
      {
         ATLASSERT(false); // is there a new load type?
      }
      pStrSave->EndUnit(); // Diaphragm
   }
   pStrSave->EndUnit(); // Ahead

   // added in version 5
   if ( m_pBridgeDesc->GetDistributionFactorMethod() == pgsTypes::DirectlyInput )
   {
      pStrSave->BeginUnit(_T("LLDF"),4.0); // Version 3 went from interior/exterior to girder by girder
                                           // Version 4 got rid of gR's

      GirderIndexType ngs = GetLldfGirderCount();
      pStrSave->Property(_T("nLLDFGirders"), ngs);

      for (GirderIndexType igs=0; igs<ngs; igs++)
      {
         pStrSave->BeginUnit(_T("LLDF_Girder"),1.0);
         LLDF& lldf = GetLLDF(igs);

         pStrSave->Property(_T("gM_Strength"), lldf.gM[0]);
         pStrSave->Property(_T("gM_Fatigue"), lldf.gM[1]);
         pStrSave->EndUnit(); // LLDF_Girder
      }

      pStrSave->EndUnit(); // LLDF
   }

   pStrSave->EndUnit();
}

void CPierData2::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   if ( !pStrLoad->BeginUnit(_T("PierDataDetails")) )
   {
      WBFL::System::BeginRequiredUnit(pStrLoad, _T("PierData"));
      Float64 version = pStrLoad->GetVersion();
      LoadOldPierData(version,pStrLoad,pProgress,_T("PierData"));
      pStrLoad->EndUnit(); // PierData

      return;
   }

   Float64 version = pStrLoad->GetVersion();
   if ( version < 10 )
   {
      LoadOldPierData(version,pStrLoad,pProgress,_T("PierDataDetails"));
      pStrLoad->EndUnit(); // PierDataDetails

      return;
   }

   m_PierID = WBFL::System::Read<IDType>(pStrLoad, _T("ID"));

   m_Station = WBFL::System::Read<Float64>(pStrLoad, _T("Station"));

   m_strOrientation = WBFL::System::Read<std::_tstring>(pStrLoad, _T("Orientation"));

   bool bIsBoundaryPier = true;
   if ( 10 < version )
   {
      bIsBoundaryPier = WBFL::System::Read<bool>(pStrLoad, _T("IsBoundaryPier"));
   }

   if ( 11 < version )
   {
      m_BoundaryConditionType = (pgsTypes::BoundaryConditionType)WBFL::System::Read<Int32>(pStrLoad, _T("PierConnectionType"));

      if ( !bIsBoundaryPier )
      {
         m_SegmentConnectionType = (pgsTypes::PierSegmentConnectionType)WBFL::System::Read<Int32>(pStrLoad, _T("SegmentConnectionType"));
      }
   }
   else if ( 10 < version && version < 12 )
   {
      if ( bIsBoundaryPier )
      {
         m_BoundaryConditionType = (pgsTypes::BoundaryConditionType)WBFL::System::Read<Int32>(pStrLoad, _T("PierConnectionType"));
      }
      else
      {
         m_SegmentConnectionType = (pgsTypes::PierSegmentConnectionType)WBFL::System::Read<Int32>(pStrLoad, _T("SegmentConnectionType"));
      }
   }
   else
   {
      m_BoundaryConditionType = (pgsTypes::BoundaryConditionType)WBFL::System::Read<Int32>(pStrLoad, _T("PierConnectionType"));

      m_SegmentConnectionType = (pgsTypes::PierSegmentConnectionType)WBFL::System::Read<Int32>(pStrLoad, _T("SegmentConnectionType"));
   }

   std::array<bool, 2> bCantilever{ false,false }; // if we load cantilever information, skip connection information below
   if ( 12 < version && version < 20)
   {
      // added in version 13, removed in version 20
      if ( const auto cantileverLength = WBFL::System::ReadOptional<Float64>(pStrLoad, _T("CantileverLength")) )
      {
         // convert span/pier defined cantilever into equivalent connection geometry
         ATLASSERT(m_PierIdx != INVALID_INDEX); // we are counting on the pier index being assigned
         pgsTypes::PierFaceType face = (m_PierIdx == 0 ? pgsTypes::Ahead : pgsTypes::Back);
         bCantilever[face] = true;
         m_GirderEndDistance[face] = *cantileverLength; // cantilever length is now the girder end distance, measured from the CLBearing
         m_EndDistanceMeasurementType[face] = ConnectionLibraryEntry::EndDistanceMeasurementType::FromBearingNormalToPier;

         m_GirderBearingOffset[face] = 0; // bearing offset is at the reference line
         m_BearingOffsetMeasurementType[face] = ConnectionLibraryEntry::BearingOffsetMeasurementType::NormalToPier;
      }
   }

   if (18 < version)
   {
      // added in version 19
      m_SlabOffset[pgsTypes::Back] = WBFL::System::Read<Float64>(pStrLoad, _T("BackSlabOffset"));

      m_SlabOffset[pgsTypes::Ahead] = WBFL::System::Read<Float64>(pStrLoad, _T("AheadSlabOffset"));
   }

   if ( 13 < version )
   {
      // added in version 14
      m_PierModelType = (pgsTypes::PierModelType)WBFL::System::Read<Int32>(pStrLoad, _T("PierModelType"));

      if ( m_PierModelType == pgsTypes::pmtPhysical )
      {
         if ( version < 15 )
         {
            // Version 15 and Ec was during beta-development of ConnectionLibraryEntryuper/ConnectionLibraryEntryplice
            // Most users probably haven't modeled the columns so it doesn't matter
            // was Ec is.... just load it and ignore it and use the default for m_Concrete
            (void)WBFL::System::Read<Float64>(pStrLoad, _T("Ec"));
         }
         else
         {
            m_Concrete.Load(pStrLoad,pProgress);
         }

         if (version > 21)
         {
             // added in version 22
             m_PierLayoutType = (pgsTypes::PierLayoutType)WBFL::System::Read<Int32>(pStrLoad, _T("PierLayoutType"));
         }

         m_RefColumnIdx = WBFL::System::Read<IndexType>(pStrLoad, _T("RefColumnIndex"));

         m_TransverseOffset = WBFL::System::Read<Float64>(pStrLoad, _T("TransverseOffset"));

         m_TransverseOffsetMeasurement = (pgsTypes::OffsetMeasurementType)WBFL::System::Read<Int32>(pStrLoad, _T("TransverseOffsetMeasurement"));

         m_XBeamHeight[pgsTypes::stLeft] = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamHeight_Left"));

         m_XBeamHeight[pgsTypes::stRight] = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamHeight_Right"));

         m_XBeamTaperHeight[pgsTypes::stLeft] = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamTaperHeight_Left"));

         m_XBeamTaperHeight[pgsTypes::stRight] = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamTaperHeight_Right"));

         m_XBeamTaperLength[pgsTypes::stLeft] = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamTaperLength_Left"));

         m_XBeamTaperLength[pgsTypes::stRight] = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamTaperLength_Right"));

         if ( 16 < version )
         {
            // Added version 17
            m_XBeamEndSlopeOffset[pgsTypes::stLeft] = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamEndSlopeOffset_Left"));

            m_XBeamEndSlopeOffset[pgsTypes::stRight] = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamEndSlopeOffset_Right"));
         }

         m_XBeamOverhang[pgsTypes::stLeft] = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamOverhang_Left"));

         m_XBeamOverhang[pgsTypes::stRight] = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamOverhang_Right"));

         m_XBeamWidth = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamWidth"));

         if (version >= 22)
         {
             m_XBeamOverhangRadius[pgsTypes::stLeft] = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamOverhangRadius_Left"));

             m_XBeamOverhangRadius[pgsTypes::stRight] = WBFL::System::Read<Float64>(pStrLoad, _T("XBeamOverhangRadius_Right"));

             if (m_PierModelType == pgsTypes::pmtPhysical)
             {
                 m_PierPoints.clear();
                 PierPointIndexType nPierPoints = WBFL::System::ReadCount(pStrLoad, _T("PierPointCount"), WBFL::System::MaxCount);
                 for (PierPointIndexType ppIdx = 0; ppIdx < nPierPoints; ppIdx++)
                 {
                     CPierPointData pierPointData(this);
                     pierPointData.Load(pStrLoad, pProgress);
                     m_PierPoints.push_back(pierPointData);
                 }
             }
         }

         if ( 15 < version )
         {
            // added int version 16
            m_ColumnFixity = (pgsTypes::ColumnLongitudinalBaseFixityType)WBFL::System::Read<Int32>(pStrLoad, _T("ColumnFixity"));

            // NOTE: during the original implementation of v3 (ConnectionLibraryEntryplice)
            // I thought we could model the longitudinal base fixity of the pier
            // as either fixed or pinned. This would give bounded results for
            // flexible footing systems. However, it turns out that the bridge
            // model is unstable before continuity is achieved if there is a
            // pin at the base of the column. For this reason, the UI has been
            // changed to allow only fixed columns and we are forcing the bridge
            // model to use only fixed base columns as well.
            if (m_ColumnFixity == pgsTypes::cftPinned)
            {
               m_ColumnFixity = pgsTypes::cftFixed;
            }
         }


         m_Columns.clear();
         m_ColumnSpacing.clear();
         m_ScallopRadii.clear();
         m_ScallopDepths.clear();

         ColumnIndexType nColumns = WBFL::System::ReadCount(pStrLoad, _T("ColumnCount"), WBFL::System::MaxCount);

         for (ColumnIndexType colIdx = 0;
             colIdx < nColumns; colIdx++)
         {
             if (colIdx > 0)
             {
                 m_ColumnSpacing.push_back(WBFL::System::Read<Float64>(pStrLoad, _T("Spacing")));

                 if (version >= 22)
                 {
                     m_ScallopRadii.push_back(WBFL::System::Read<Float64>(pStrLoad, _T("Radii")));
                 }
                 else
                 {
                     m_ScallopRadii.push_back(
                         WBFL::Units::ConvertToSysUnits(
                             10.0, WBFL::Units::Measure::Feet));
                 }
             }

             if (version >= 22)
             {
                 m_ScallopDepths.push_back(WBFL::System::Read<Float64>(pStrLoad, _T("Depths")));
             }
             else
             {
                 m_ScallopDepths.push_back(
                     WBFL::Units::ConvertToSysUnits(
                         5.0, WBFL::Units::Measure::Feet));
             }

             CColumnData columnData(this);
             columnData.Load(pStrLoad, pProgress);
             m_Columns.push_back(columnData);
         }

      }
   }
   
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("Back"));

   Float64 back_version = pStrLoad->GetVersion();

   // NOTE: for the next 4 items... starting with version 20, the explicit cantilever dimension is removed and cantilevers are modeled
   // exclusively with connection geometry. If we loaded a cantilever dimension above (as defined by bCantilever[]), the don't alter
   // the connection information (we still have to load the information, but we just discard it)
   m_GirderEndDistance[pgsTypes::Back] = bCantilever[pgsTypes::Back] ? m_GirderEndDistance[pgsTypes::Back] : WBFL::System::Read<Float64>(pStrLoad, _T("GirderEndDistance"));

   m_EndDistanceMeasurementType[pgsTypes::Back] = bCantilever[pgsTypes::Back] ? m_EndDistanceMeasurementType[pgsTypes::Back] : ConnectionLibraryEntry::EndDistanceMeasurementTypeFromString(WBFL::System::Read<std::_tstring>(pStrLoad, _T("EndDistanceMeasurementType")).c_str());

   m_GirderBearingOffset[pgsTypes::Back] = bCantilever[pgsTypes::Back] ? m_GirderBearingOffset[pgsTypes::Back] : WBFL::System::Read<Float64>(pStrLoad, _T("GirderBearingOffset"));

   m_BearingOffsetMeasurementType[pgsTypes::Back] = bCantilever[pgsTypes::Back] ? m_BearingOffsetMeasurementType[pgsTypes::Back] : ConnectionLibraryEntry::BearingOffsetMeasurementTypeFromString(WBFL::System::Read<std::_tstring>(pStrLoad, _T("BearingOffsetMeasurementType")).c_str());

   // Some gymnastics to load support width from older versions and assign to bearingdata. Assign to first bearing on bearing line
   if (version < 18)
   {
      Float64 suppwidth;
      suppwidth = WBFL::System::Read<Float64>(pStrLoad, _T("SupportWidth"));

      CBearingData2 bd;
      bd.Length = suppwidth;
      m_BearingData[pgsTypes::Back].push_back(bd);
   }
   else
   {
      // Bearing Data in vers 18 or later
      if (m_pBridgeDesc->GetBearingType() != pgsTypes::brtBridge)
      {
         WBFL::System::BeginRequiredUnit(pStrLoad, _T("BearingDataVec"));

         Uint32 cnt = static_cast<Int32>(WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount));

         try 
         {
         for (Uint32 ib = 0; ib < cnt; ib++)
         {
            CBearingData2 bd;
            bd.Load(pStrLoad, pProgress);
            m_BearingData[pgsTypes::Back].push_back(bd);
         }

         pStrLoad->EndUnit();
      }
         catch (...)
         {
            // This was a bug in ConnectionLibraryEntryuper version 4.0.10. The program could write out a value of cnt==1, but then have no data to read.
            ATLASSERT(cnt == 1);
            pStrLoad->EndUnit();
         }
      }
   }

   if ( back_version < 2 )
   {
      if ( !::IsBridgeSpacing(m_pBridgeDesc->GetGirderSpacingType()) )
      {
         m_GirderSpacing[pgsTypes::Back].Load(pStrLoad,pProgress);
      }
   }
   else
   {
      if ( HasSpacing(bIsBoundaryPier) )
      {
         m_GirderSpacing[pgsTypes::Back].Load(pStrLoad,pProgress);
      }
   }

   {
      WBFL::System::BeginRequiredUnit(pStrLoad, _T("Diaphragm"));
      m_DiaphragmWidth[pgsTypes::Back] = WBFL::System::Read<Float64>(pStrLoad, _T("DiaphragmWidth"));
      if (m_DiaphragmWidth[pgsTypes::Back] < 0)
      {
         // there was a bug that split the -1 between two sides of the pier
         // so the resulting width was taken to be -0.5... this is wrong
         // reset to -1
         m_DiaphragmWidth[pgsTypes::Back] = -1;
      }

      m_DiaphragmHeight[pgsTypes::Back] = WBFL::System::Read<Float64>(pStrLoad, _T("DiaphragmHeight"));

      // there was a bug in version 2.8.2 that caused the DiaphragmLoadType to
      // be omitted when it was set to "DontApply". If there is a problem loading
      // the DiaphragmLoadType, assume it should be "DontApply"
      std::_tstring tmp = WBFL::System::ReadOptional<std::_tstring>(pStrLoad, _T("DiaphragmLoadType")).value_or(_T("DontApply"));
      if (tmp == _T("ApplyAtBearingCenterline"))
      {
         m_DiaphragmLoadType[pgsTypes::Back] = ConnectionLibraryEntry::DiaphragmLoadType::ApplyAtBearingCenterline;
      }
      else if (tmp == _T("ApplyAtSpecifiedLocation"))
      {
         m_DiaphragmLoadType[pgsTypes::Back] = ConnectionLibraryEntry::DiaphragmLoadType::ApplyAtSpecifiedLocation;

         m_DiaphragmLoadLocation[pgsTypes::Back] = WBFL::System::Read<Float64>(pStrLoad, _T("DiaphragmLoadLocation"));
      }
      else if (tmp == _T("DontApply"))
      {
         m_DiaphragmLoadType[pgsTypes::Back] = ConnectionLibraryEntry::DiaphragmLoadType::DontApply;
      }
      else
      {
         THROW_LOAD(InvalidFileFormat,pStrLoad);
      }

      pStrLoad->EndUnit(); // Diaphragm
   }

   pStrLoad->EndUnit(); // Back

   WBFL::System::BeginRequiredUnit(pStrLoad, _T("Ahead"));

   Float64 ahead_version = pStrLoad->GetVersion();

   // NOTE: for the next 4 items... starting with version 20, the explicit cantilever dimension is removed and cantilevers are modeled
   // exclusively with connection geometry. If we loaded a cantilever dimension above (as defined by bCantilever[]), the don't alter
   // the connection information (we still have to load the information, but we just discard it)
   m_GirderEndDistance[pgsTypes::Ahead] = bCantilever[pgsTypes::Ahead] ? m_GirderEndDistance[pgsTypes::Ahead] : WBFL::System::Read<Float64>(pStrLoad, _T("GirderEndDistance"));

   m_EndDistanceMeasurementType[pgsTypes::Ahead] = bCantilever[pgsTypes::Ahead] ? m_EndDistanceMeasurementType[pgsTypes::Ahead] : ConnectionLibraryEntry::EndDistanceMeasurementTypeFromString(WBFL::System::Read<std::_tstring>(pStrLoad, _T("EndDistanceMeasurementType")).c_str());

   m_GirderBearingOffset[pgsTypes::Ahead] = bCantilever[pgsTypes::Ahead] ? m_GirderBearingOffset[pgsTypes::Ahead] : WBFL::System::Read<Float64>(pStrLoad, _T("GirderBearingOffset"));

   m_BearingOffsetMeasurementType[pgsTypes::Ahead] = bCantilever[pgsTypes::Ahead] ? m_BearingOffsetMeasurementType[pgsTypes::Ahead] : ConnectionLibraryEntry::BearingOffsetMeasurementTypeFromString(WBFL::System::Read<std::_tstring>(pStrLoad, _T("BearingOffsetMeasurementType")).c_str());

   if (version < 18)
   {
      Float64 suppwidth;
      suppwidth = WBFL::System::Read<Float64>(pStrLoad, _T("SupportWidth"));

      CBearingData2 bd;
      bd.Length = suppwidth;
      m_BearingData[pgsTypes::Ahead].push_back(bd);
   }
   else
   {
      // Bearing Data in vers 18 or later
      if (m_pBridgeDesc->GetBearingType() != pgsTypes::brtBridge)
      {
         WBFL::System::BeginRequiredUnit(pStrLoad, _T("BearingDataVec"));

         Uint32 cnt = static_cast<Int32>(WBFL::System::ReadCount(pStrLoad, _T("Count"), WBFL::System::MaxCount));

         try
         {
         for (Uint32 ib = 0; ib < cnt; ib++)
         {
            CBearingData2 bd;
            bd.Load(pStrLoad, pProgress);
            m_BearingData[pgsTypes::Ahead].push_back(bd);
         }

         pStrLoad->EndUnit();
         }
         catch (...)
         {
            // This was a bug in ConnectionLibraryEntryuper version 4.0.10. The program could write out a value of cnt==1, but then have no data to read.
            ATLASSERT(cnt == 1);
            pStrLoad->EndUnit();
         }
      }
   }

   if ( ahead_version < 2 )
   {
      if ( !::IsBridgeSpacing(m_pBridgeDesc->GetGirderSpacingType()) )
      {
         m_GirderSpacing[pgsTypes::Ahead].Load(pStrLoad,pProgress);
      }
   }
   else
   {
      if ( HasSpacing(bIsBoundaryPier) )
      {
         m_GirderSpacing[pgsTypes::Ahead].Load(pStrLoad,pProgress);
      }
   }


   {
      WBFL::System::BeginRequiredUnit(pStrLoad, _T("Diaphragm"));
      m_DiaphragmWidth[pgsTypes::Ahead] = WBFL::System::Read<Float64>(pStrLoad, _T("DiaphragmWidth"));
      if (m_DiaphragmWidth[pgsTypes::Ahead] < 0)
      {
         // there was a bug that split the -1 between two sides of the pier
         // so the resulting width was taken to be -0.5... this is wrong
         // reset to -1
         m_DiaphragmWidth[pgsTypes::Ahead] = -1;
      }

      m_DiaphragmHeight[pgsTypes::Ahead] = WBFL::System::Read<Float64>(pStrLoad, _T("DiaphragmHeight"));

      // there was a bug in version 2.8.2 that caused the DiaphragmLoadType to
      // be omitted when it was set to "DontApply". If there is a problem loading
      // the DiaphragmLoadType, assume it should be "DontApply"
      std::_tstring tmp = WBFL::System::ReadOptional<std::_tstring>(pStrLoad, _T("DiaphragmLoadType")).value_or(_T("DontApply"));
      if (tmp == _T("ApplyAtBearingCenterline"))
      {
         m_DiaphragmLoadType[pgsTypes::Ahead] = ConnectionLibraryEntry::DiaphragmLoadType::ApplyAtBearingCenterline;
      }
      else if (tmp == _T("ApplyAtSpecifiedLocation"))
      {
         m_DiaphragmLoadType[pgsTypes::Ahead] = ConnectionLibraryEntry::DiaphragmLoadType::ApplyAtSpecifiedLocation;

         m_DiaphragmLoadLocation[pgsTypes::Ahead] = WBFL::System::Read<Float64>(pStrLoad, _T("DiaphragmLoadLocation"));
      }
      else if (tmp == _T("DontApply"))
      {
         m_DiaphragmLoadType[pgsTypes::Ahead] = ConnectionLibraryEntry::DiaphragmLoadType::DontApply;
      }
      else
      {
         THROW_LOAD(InvalidFileFormat,pStrLoad);
      }

      pStrLoad->EndUnit(); // Diaphragm
   }
   pStrLoad->EndUnit(); // Ahead


   if ( m_pBridgeDesc->GetDistributionFactorMethod() == pgsTypes::DirectlyInput )
   {
      pStrLoad->BeginUnit(_T("LLDF"));
      Float64 lldf_version = pStrLoad->GetVersion();

      if ( lldf_version < 3 )
      {
         // Prior to version 3, factors were for interior and exterior only
         Float64 gM[2][2];

         if ( lldf_version < 2 )
         {
            const auto gM_InteriorValue = WBFL::System::Read<Float64>(pStrLoad, _T("gM_Interior"));

            gM[pgsTypes::Interior][0] = gM_InteriorValue;
            gM[pgsTypes::Interior][1] = gM_InteriorValue;

            const auto gM_ExteriorValue = WBFL::System::Read<Float64>(pStrLoad, _T("gM_Exterior"));

            gM[pgsTypes::Exterior][0] = gM_ExteriorValue;
            gM[pgsTypes::Exterior][1] = gM_ExteriorValue;

            // Reaction lldf's were removed in version 4 (pierdata version 21). Load them, but don't use them
            (void)WBFL::System::Read<Float64>(pStrLoad, _T("gR_Interior"));

            (void)WBFL::System::Read<Float64>(pStrLoad, _T("gR_Exterior"));
         }
         else
         {
            gM[pgsTypes::Interior][0] = WBFL::System::Read<Float64>(pStrLoad, _T("gM_Interior_Strength"));

            gM[pgsTypes::Exterior][0] = WBFL::System::Read<Float64>(pStrLoad, _T("gM_Exterior_Strength"));

            // Reaction lldf's were removed in pierdata version 21. Load them, but don't use them
            (void)WBFL::System::Read<Float64>(pStrLoad, _T("gR_Interior_Strength"));

            (void)WBFL::System::Read<Float64>(pStrLoad, _T("gR_Exterior_Strength"));

            gM[pgsTypes::Interior][1] = WBFL::System::Read<Float64>(pStrLoad, _T("gM_Interior_Fatigue"));

            gM[pgsTypes::Exterior][1] = WBFL::System::Read<Float64>(pStrLoad, _T("gM_Exterior_Fatigue"));

            (void)WBFL::System::Read<Float64>(pStrLoad, _T("gR_Interior_Fatigue")); // no longer used

            (void)WBFL::System::Read<Float64>(pStrLoad, _T("gR_Exterior_Fatigue"));
         }

         // Move interior and exterior factors into first two slots in df vector. We will 
         // need to move them into all girder slots once this object is fully connected to the bridge
         m_bDistributionFactorsFromOlderVersion = true;

         LLDF df;
         df.gM[0] = gM[pgsTypes::Exterior][0];
         df.gM[1] = gM[pgsTypes::Exterior][1];

         m_LLDFs.push_back(df); // First in list is exterior

         df.gM[0] = gM[pgsTypes::Interior][0];
         df.gM[1] = gM[pgsTypes::Interior][1];

         m_LLDFs.push_back(df); // Second is interior
      }
      else
      {
         // distribution factors by girder
         IndexType ng = WBFL::System::ReadCount(pStrLoad, _T("nLLDFGirders"), WBFL::System::MaxCount);


         for (IndexType ig=0; ig<ng; ig++)
         {
            LLDF lldf;

            WBFL::System::BeginRequiredUnit(pStrLoad, _T("LLDF_Girder"));

            lldf.gM[0] = WBFL::System::Read<Float64>(pStrLoad, _T("gM_Strength"));

            if (lldf_version < 4)
            {
               (void)WBFL::System::Read<Float64>(pStrLoad, _T("gR_Strength")); // no longer used in version 4
            }

            lldf.gM[1] = WBFL::System::Read<Float64>(pStrLoad, _T("gM_Fatigue"));

            if (lldf_version < 4)
            {
               (void)WBFL::System::Read<Float64>(pStrLoad, _T("gR_Fatigue"));
            }

            pStrLoad->EndUnit(); // LLDF

            m_LLDFs.push_back(lldf);
         }
      }

      pStrLoad->EndUnit();
   }

   pStrLoad->EndUnit(); // PierDataDetails

   PGS_ASSERT_VALID;
}

void CPierData2::MakeCopy(const CPierData2& rOther,bool bCopyDataOnly)
{
   if ( !bCopyDataOnly )
   {
      m_PierIdx = rOther.m_PierIdx;
      m_PierID  = rOther.m_PierID;
   }

   m_Station               = rOther.m_Station;
   m_strOrientation        = rOther.m_strOrientation;
   Orientation             = rOther.Orientation;
   Angle                   = rOther.Angle;

   m_PierModelType = rOther.m_PierModelType;
   m_PierLayoutType = rOther.m_PierLayoutType;
   m_RefColumnIdx = rOther.m_RefColumnIdx;
   m_TransverseOffset = rOther.m_TransverseOffset;
   m_TransverseOffsetMeasurement = rOther.m_TransverseOffsetMeasurement;

   m_SlabOffset = rOther.m_SlabOffset;

   m_ColumnFixity = rOther.m_ColumnFixity;
   m_ColumnSpacing = rOther.m_ColumnSpacing;
   m_Columns = rOther.m_Columns;

   m_ScallopDepths = rOther.m_ScallopDepths;
   m_ScallopRadii = rOther.m_ScallopRadii;

   m_PierPoints = rOther.m_PierPoints;

   m_Concrete = rOther.m_Concrete;
   m_XBeamWidth = rOther.m_XBeamWidth;

   for ( int i = 0; i < 2; i++ )
   {
      m_XBeamHeight[i] = rOther.m_XBeamHeight[i];
      m_XBeamTaperHeight[i] = rOther.m_XBeamTaperHeight[i];
      m_XBeamTaperLength[i] = rOther.m_XBeamTaperLength[i];
      m_XBeamEndSlopeOffset[i] = rOther.m_XBeamEndSlopeOffset[i];
      m_XBeamOverhang[i]    = rOther.m_XBeamOverhang[i];
      m_XBeamOverhangRadius[i]    = rOther.m_XBeamOverhangRadius[i];

      m_GirderEndDistance[i]            = rOther.m_GirderEndDistance[i];
      m_EndDistanceMeasurementType[i]   = rOther.m_EndDistanceMeasurementType[i];
      m_GirderBearingOffset[i]          = rOther.m_GirderBearingOffset[i];
      m_BearingOffsetMeasurementType[i] = rOther.m_BearingOffsetMeasurementType[i];
      m_BearingData[i]                  = rOther.m_BearingData[i];

      m_GirderSpacing[i] = rOther.m_GirderSpacing[i];
      m_GirderSpacing[i].SetPier(this);

      m_DiaphragmHeight[i]       = rOther.m_DiaphragmHeight[i];       
      m_DiaphragmWidth[i]        = rOther.m_DiaphragmWidth[i];
      m_DiaphragmLoadType[i]     = rOther.m_DiaphragmLoadType[i];
      m_DiaphragmLoadLocation[i] = rOther.m_DiaphragmLoadLocation[i];
   }

   m_LLDFs = rOther.m_LLDFs;
   m_bDistributionFactorsFromOlderVersion = rOther.m_bDistributionFactorsFromOlderVersion;
   
   if ( m_pBridgeDesc && rOther.GetBridgeDescription() )
   {
      // If this pier is part of a bridge, use the SetXXXConnectionType method so
      // girder segments are split/joined as necessary for the new connection types
      if ( IsBoundaryPier() )
      {
         SetBoundaryConditionType(rOther.m_BoundaryConditionType);
      }
      else
      {
         const CClosureJointData* pClosure = rOther.GetClosureJoint(0);
         EventIndexType eventIdx = rOther.GetBridgeDescription()->GetTimelineManager()->GetCastClosureJointEventIndex(pClosure);
         SetSegmentConnectionType(rOther.m_SegmentConnectionType,eventIdx);
      }
   }
   else
   {
      // If this pier is not part of a bridge, just capture the data
      m_BoundaryConditionType = rOther.m_BoundaryConditionType;
      m_SegmentConnectionType = rOther.m_SegmentConnectionType;
   }

   PGS_ASSERT_VALID;
}

void CPierData2::MakeAssignment(const CPierData2& rOther)
{
   MakeCopy( rOther, false /*copy everything*/ );
}

void CPierData2::SetIndex(PierIndexType pierIdx)
{
   m_PierIdx = pierIdx;
}

void CPierData2::SetID(PierIDType pierID)
{
   m_PierID = pierID;
}

PierIndexType CPierData2::GetIndex() const
{
   return m_PierIdx;
}

PierIDType CPierData2::GetID() const
{
   return m_PierID;
}

void CPierData2::SetBridgeDescription(CBridgeDescription2* pBridge)
{
   m_pBridgeDesc = pBridge;
}

const CBridgeDescription2* CPierData2::GetBridgeDescription() const
{
   return m_pBridgeDesc;
}

CBridgeDescription2* CPierData2::GetBridgeDescription()
{
   return m_pBridgeDesc;
}

void CPierData2::SetSpan(pgsTypes::PierFaceType face,CSpanData2* pSpan)
{
   if ( face == pgsTypes::Back )
   {
      m_pPrevSpan = pSpan;
   }
   else
   {
      m_pNextSpan = pSpan;
   }

   ValidateBoundaryConditionType();
}

void CPierData2::SetSpans(CSpanData2* pPrevSpan,CSpanData2* pNextSpan)
{
   m_pPrevSpan = pPrevSpan;
   m_pNextSpan = pNextSpan;
}

CSpanData2* CPierData2::GetPrevSpan()
{
   return m_pPrevSpan;
}

CSpanData2* CPierData2::GetNextSpan()
{
   return m_pNextSpan;
}

CSpanData2* CPierData2::GetSpan(pgsTypes::PierFaceType face)
{
   return (face == pgsTypes::Ahead ? m_pNextSpan : m_pPrevSpan);
}

const CSpanData2* CPierData2::GetPrevSpan() const
{
   return m_pPrevSpan;
}

const CSpanData2* CPierData2::GetNextSpan() const
{
   return m_pNextSpan;
}

const CSpanData2* CPierData2::GetSpan(pgsTypes::PierFaceType face) const
{
   return (face == pgsTypes::Ahead ? m_pNextSpan : m_pPrevSpan);
}

CGirderGroupData* CPierData2::GetPrevGirderGroup()
{
   return m_pBridgeDesc ? m_pBridgeDesc->GetGirderGroup(m_pPrevSpan) : nullptr;
}

CGirderGroupData* CPierData2::GetNextGirderGroup()
{
   return m_pBridgeDesc ? m_pBridgeDesc->GetGirderGroup(m_pNextSpan) : nullptr;
}

CGirderGroupData* CPierData2::GetGirderGroup(pgsTypes::PierFaceType face)
{
   return (face == pgsTypes::Ahead ? GetNextGirderGroup() : GetPrevGirderGroup());
}

const CGirderGroupData* CPierData2::GetPrevGirderGroup() const
{
   return (m_pBridgeDesc ? m_pBridgeDesc->GetGirderGroup(m_pPrevSpan) : nullptr);
}

const CGirderGroupData* CPierData2::GetNextGirderGroup() const
{
   return (m_pBridgeDesc ? m_pBridgeDesc->GetGirderGroup(m_pNextSpan) : nullptr);
}

const CGirderGroupData* CPierData2::GetGirderGroup(pgsTypes::PierFaceType face) const
{
   return (face == pgsTypes::Ahead ? GetNextGirderGroup() : GetPrevGirderGroup());
}

Float64 CPierData2::GetStation() const
{
   return m_Station;
}

void CPierData2::SetStation(Float64 station)
{
   m_Station = station;
}

LPCTSTR CPierData2::GetOrientation() const
{
   return m_strOrientation.c_str();
}

void CPierData2::SetOrientation(LPCTSTR strOrientation)
{
   m_strOrientation = strOrientation;
}

pgsTypes::BoundaryConditionType CPierData2::GetBoundaryConditionType() const
{
   ATLASSERT(IsBoundaryPier()); // only applicable to boundary piers
   return m_BoundaryConditionType;
}

void CPierData2::SetBoundaryConditionType(pgsTypes::BoundaryConditionType newType)
{
   pgsTypes::BoundaryConditionType oldType = m_BoundaryConditionType;
   if (oldType == newType)
   {
      return; // nothing is changing
   }

   m_BoundaryConditionType = newType;

   if (!m_pBridgeDesc)
   {
      return; // can't do anything else if this pier isn't attached to a bridge
   }

   // fix up the deck casting model
   EventIndexType castDeckEventIdx = m_pBridgeDesc->GetTimelineManager()->GetCastDeckEventIndex();
   if (castDeckEventIdx != INVALID_INDEX)
   {
      CTimelineEvent* pEvent = m_pBridgeDesc->GetTimelineManager()->GetEventByIndex(castDeckEventIdx);
      CCastDeckActivity& castDeckActivity = pEvent->GetCastDeckActivity();
      PierIndexType pierIdx = GetIndex();

      bool bIsOldBCContinuous = IsContinuousBoundaryCondition(oldType);
      bool bIsNewBCContinuous = IsContinuousBoundaryCondition(newType);
      if (bIsOldBCContinuous && !bIsNewBCContinuous)
      {
         // remove neg moment casting region for this pier
         castDeckActivity.RemoveNegMomentRegion(pierIdx);
      }
      else if (!bIsOldBCContinuous && bIsNewBCContinuous)
      {
         // add neg moment casting region for this pier
         castDeckActivity.AddNegMomentRegion(pierIdx);
      }
   }
}

pgsTypes::PierSegmentConnectionType CPierData2::GetSegmentConnectionType() const
{
   ATLASSERT(IsInteriorPier()); //  only applicable to interior piers
   return m_SegmentConnectionType;
}

void CPierData2::SetSegmentConnectionType(pgsTypes::PierSegmentConnectionType newType,EventIndexType castClosureJointEvent)
{
   pgsTypes::PierSegmentConnectionType oldType = m_SegmentConnectionType;

   if ( oldType == newType )
   {
      return; // nothing is changing
   }

   if ( !m_pBridgeDesc )
   {
      m_SegmentConnectionType = newType;
      return; // can't do anything else if this pier isn't attached to a bridge
   }

   if ( newType == pgsTypes::psctContinuousSegment || newType == pgsTypes::psctIntegralSegment )
   {
      // connection has changed to continuous segments... join segments at this pier
      CGirderGroupData* pGroup = GetGirderGroup(pgsTypes::Ahead);
      ATLASSERT(pGroup == GetGirderGroup(pgsTypes::Back)); // this pier must be in the middle of a group
                                                             // to make the segments continuous

      // remove the closure joints at this pier from the timeline manager
      CClosureJointData* pClosure = GetClosureJoint(0);
      if ( pClosure )
      {
         CTimelineManager* pTimelineMgr = m_pBridgeDesc->GetTimelineManager();
         EventIndexType eventIdx = pTimelineMgr->GetCastClosureJointEventIndex(pClosure);
         pTimelineMgr->GetEventByIndex(eventIdx)->GetCastClosureJointActivity().RemovePier(GetID());
      }

      GirderIndexType nGirders = pGroup->GetGirderCount();
      for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
      {
         CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
         pGirder->JoinSegmentsAtPier(m_PierIdx);
      }

      // now that the segments are jointed, change the connection type at this pier
      m_SegmentConnectionType = newType;
   }
   else if ( oldType == pgsTypes::psctContinuousSegment || oldType == pgsTypes::psctIntegralSegment )
   {
      // connection has changed from continuous segments... split segments at this pier

      CGirderGroupData* pGroup = GetGirderGroup(pgsTypes::Ahead);
      ATLASSERT(pGroup == GetGirderGroup(pgsTypes::Back)); // this pier must be in the middle of a group
                                                            // to make the segments continuous

      GirderIndexType nGirders = pGroup->GetGirderCount();
      for ( GirderIndexType gdrIdx = 0; gdrIdx < nGirders; gdrIdx++ )
      {
         CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
         pGirder->SplitSegmentsAtPier(m_PierIdx); // a closure joint is modeled in a "default" event... usually the same event as other closure joints are installed
      }

      // now that the segments are split, change the connection type at this pier
      m_SegmentConnectionType = newType;

      // add the closure joint casting events to the timeline manager.
      CTimelineManager* pTimelineMgr = m_pBridgeDesc->GetTimelineManager();
      CClosureJointData* pClosureJoint = GetClosureJoint(0);
      pTimelineMgr->SetCastClosureJointEventByIndex(pClosureJoint, castClosureJointEvent);

      m_GirderSpacing[pgsTypes::Back].SetGirderCount(nGirders);
      m_GirderSpacing[pgsTypes::Ahead].SetGirderCount(nGirders);
   }
   else
   {
      // type has changed, but no modifications are required
      m_SegmentConnectionType = newType;
   }
}

CPierData2::PierConnectionFlags CPierData2::IsConnectionDataAvailable() const
{
   // First check if we possibly have connection data. Exterior piers always do
   bool hasConnectionData(true);
   if (IsInteriorPier())
   {
      hasConnectionData = !(m_SegmentConnectionType == pgsTypes::psctContinuousSegment || m_SegmentConnectionType == pgsTypes::psctIntegralSegment);
   }

   if (hasConnectionData)
   {
      int startface = (GetPrevSpan() != nullptr) ? 1 : 0;
      int endface   = (GetNextSpan() != nullptr) ? 2 : 0;

      CPierData2::PierConnectionFlags flag = (CPierData2::PierConnectionFlags)(startface | endface);
      return flag;
   }
   else
   {
      return  pcfNoConnections;
   }
}

bool CPierData2::SetGirderEndDistance(pgsTypes::PierFaceType face,Float64 endDist,ConnectionLibraryEntry::EndDistanceMeasurementType measure)
{
   if (endDist != m_GirderEndDistance[face] || measure != m_EndDistanceMeasurementType[face])
   {
      m_GirderEndDistance[face] = endDist;
      m_EndDistanceMeasurementType[face] = measure;
      return true;
   }
   else
   {
      return false;
   }
}

std::pair<Float64, ConnectionLibraryEntry::EndDistanceMeasurementType> CPierData2::GetGirderEndDistance(pgsTypes::PierFaceType face,bool bRaw) const
{
#ifdef DEBUG
   // Check if caller has any business asking for connection data
   if (!bRaw)
   {
      CPierData2::PierConnectionFlags flag = IsConnectionDataAvailable();
      if (pgsTypes::Ahead == face)
      {
         ATLASSERT(pcfBothFaces == flag || pcfAheadOnly == flag);
      }
      else
      {
         ATLASSERT(pcfBothFaces == flag || pcfBackOnly == flag);
      }
   }
#endif // DEBUG

   return { m_GirderEndDistance[face], m_EndDistanceMeasurementType[face] };
}

bool CPierData2::SetBearingOffset(pgsTypes::PierFaceType face, Float64 offset, ConnectionLibraryEntry::BearingOffsetMeasurementType measure)
{
   if (m_GirderBearingOffset[face] != offset || m_BearingOffsetMeasurementType[face] != measure)
   {
      m_GirderBearingOffset[face] = offset;
      m_BearingOffsetMeasurementType[face] = measure;
      return true;
   }
   else
   {
      return false;
   }
}

std::pair<Float64, ConnectionLibraryEntry::BearingOffsetMeasurementType> CPierData2::GetBearingOffset(pgsTypes::PierFaceType face,bool bRaw) const
{
#ifdef DEBUG
   // Check if caller has any business asking for connection data
   if (!bRaw)
   {
      CPierData2::PierConnectionFlags flag = IsConnectionDataAvailable();
      if (pgsTypes::Ahead == face)
      {
         ATLASSERT(pcfBothFaces == flag || pcfAheadOnly == flag);
      }
      else
      {
         ATLASSERT(pcfBothFaces == flag || pcfBackOnly == flag);
      }
   }
#endif // DEBUG

   return { m_GirderBearingOffset[face], m_BearingOffsetMeasurementType[face] };
}

void CPierData2::SetBearingData(pgsTypes::PierFaceType face, const CBearingData2 & bd)
{
   // Interior piers have a single bearing - use ahead slot to store
   if (IsInteriorPier())
   {
      face = pgsTypes::Ahead;
   }

   m_BearingData[face].clear();
   m_BearingData[face].push_back(bd);

   ProtectBearingData();
}

void CPierData2::SetBearingData(GirderIndexType gdrIdx, pgsTypes::PierFaceType face, const CBearingData2 & bd)
{
   if (IsInteriorPier())
   {
      face = pgsTypes::Ahead;
   }

   ProtectBearingData();
   ATLASSERT(gdrIdx < m_BearingData[face].size());

   m_BearingData[face][gdrIdx] = bd;
}

void CPierData2::MirrorBearingData(pgsTypes::PierFaceType face)
{
   if (face==pgsTypes::Ahead)
   {
      m_BearingData[pgsTypes::Back] = m_BearingData[pgsTypes::Ahead];
   }
   else
   {
      m_BearingData[pgsTypes::Ahead] = m_BearingData[pgsTypes::Back];
   }
}

CBearingData2* CPierData2::GetBearingData(GirderIndexType gdrIdx, pgsTypes::PierFaceType face)
{
   ProtectBearingData();
   ATLASSERT(gdrIdx < m_BearingData[face].size());

   return &m_BearingData[face][gdrIdx];
}

const CBearingData2* CPierData2::GetBearingData(GirderIndexType gdrIdx, pgsTypes::PierFaceType face) const
{
   ProtectBearingData();
   ATLASSERT(gdrIdx < m_BearingData[face].size());

   return &m_BearingData[face][gdrIdx];
}

const std::vector<CBearingData2> CPierData2::GetPierBearingData(pgsTypes::PierFaceType face) const
{
    // Interior piers have a single bearing - use ahead slot to store
    if (IsInteriorPier())
    {
        face = pgsTypes::Ahead;
    }

    return m_BearingData[face];
}

Float64 CPierData2::GetSupportWidth(GirderIndexType gdrIdx, pgsTypes::PierFaceType face) const
{
   ProtectBearingData();
   ATLASSERT(gdrIdx < m_BearingData[face].size());

   return m_BearingData[face][gdrIdx].Length;
}

Float64 CPierData2::GetNetBearingHeight(GirderIndexType gdrIdx, pgsTypes::PierFaceType face) const
{
   ProtectBearingData();
   ATLASSERT(gdrIdx < m_BearingData[face].size());

   const CBearingData2& rb = m_BearingData[face][gdrIdx];
   return rb.GetNetBearingHeight();
}

void CPierData2::ProtectBearingData() const
{
   // This function keeps bearing data from being compromised when the bearing type (bridge, pier, girder) changes
   ATLASSERT(0 == (int)pgsTypes::Ahead); // whole scheme below breaks if this is not true

   for (Uint32 i = 0; i < 2; i++)
   {
      pgsTypes::PierFaceType face = (pgsTypes::PierFaceType)i;

      const CSpanData2* pSpan = GetSpan(face);
      if (pSpan)
      {
         // First: Compare size of our collection with current number of girders and resize if they don't match
         GirderIndexType nGirders = max(1, GetGirderCount(face));
         IndexType nBrgs = m_BearingData[face].size();

         if (nBrgs == 0)
         {
            // probably switched from brtBridge. Get bearing data from bridge and assign as a default
            const CBearingData2* pdefVal = m_pBridgeDesc->GetBearingData();
            m_BearingData[face].assign(nGirders, *pdefVal);
         }
         else if (nBrgs < nGirders)
         {
            // More girders than data - use back value for remaining girders
            CBearingData2 back = m_BearingData[face].back();

            m_BearingData[face].reserve(nGirders); // performance
            for (IndexType i = nBrgs; i < nGirders; i++)
            {
               m_BearingData[face].push_back(back);
            }
         }
         else if (nGirders < nBrgs)
         {
            // more bearings than girders - truncate
            m_BearingData[face].resize(nGirders);
         }
      }

      if (i == 0 && IsInteriorPier())
      {
         // Interior piers have a single bearing line. Enforce this
         m_BearingData[pgsTypes::Back] = m_BearingData[pgsTypes::Ahead];
         break;
      }
   }
}

GirderIndexType CPierData2::GetGirderCount(pgsTypes::PierFaceType face) const
{
   const CSpanData2* pSpan = GetSpan(face);
   if ( pSpan )
   {
      const CGirderGroupData* pGroup = pSpan->GetBridgeDescription()->GetGirderGroup(pSpan);
      return pGroup->GetGirderCount();
   }
   else
   {
      ATLASSERT(0); // probably should be protected by caller
      return 0;
   }
}

void CPierData2::SetGirderSpacing(pgsTypes::PierFaceType pierFace,const CGirderSpacing2& spacing)
{
   m_GirderSpacing[pierFace] = spacing;
   m_GirderSpacing[pierFace].SetPier(this);
}

CGirderSpacing2* CPierData2::GetGirderSpacing(pgsTypes::PierFaceType pierFace)
{
   return &m_GirderSpacing[pierFace];
}

const CGirderSpacing2* CPierData2::GetGirderSpacing(pgsTypes::PierFaceType pierFace) const
{
   return &m_GirderSpacing[pierFace];
}

CClosureJointData* CPierData2::GetClosureJoint(GirderIndexType gdrIdx)
{
   if ( IsBoundaryPier() )
   {
      ATLASSERT(false); // why are you asking for a closure joint at a boundary pier? it doesn't have one
      return nullptr;
   }

   if ( m_SegmentConnectionType == pgsTypes::psctContinuousSegment || m_SegmentConnectionType == pgsTypes::psctIntegralSegment )
   {
      return nullptr;
   }

   // If there is a closure at this pier, then this pier is in the middle of a group
   // so the group on the ahead and back side of this pier are the same. There can't
   // be a closure here if this is an end pier
   CGirderGroupData* pGroup = GetGirderGroup(pgsTypes::Ahead); // get on ahead side... could be back side
   if ( pGroup == nullptr )
   {
      return nullptr;
   }

   CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
   SegmentIndexType nSegments = pGirder->GetSegmentCount();
   for ( SegmentIndexType segIdx = 0; segIdx < nSegments-1; segIdx++ )
   {
      // NOTE: nSegments-1 because there is one less closure than segments
      // no need to check the right end of the last segment as there isn't a closure there)
      CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
      CClosureJointData* pClosure = pSegment->GetClosureJoint(pgsTypes::metEnd);
      if ( pClosure->GetPier() == this )
      {
         return pClosure;
      }
   }

   return nullptr;
}

const CClosureJointData* CPierData2::GetClosureJoint(GirderIndexType gdrIdx) const
{
   if ( IsBoundaryPier() )
   {
      ATLASSERT(false); // why are you asking for a closure joint at a boundary pier? it doesn't have one
      return nullptr;
   }

   if ( m_SegmentConnectionType == pgsTypes::psctContinuousSegment || m_SegmentConnectionType == pgsTypes::psctIntegralSegment )
   {
      return nullptr;
   }

   // If there is a closure at this pier, then this pier is in the middle of a group
   // so the group on the ahead and back side of this pier are the same. There can't
   // be a closure here if this is an end pier
   const CGirderGroupData* pGroup = GetGirderGroup(pgsTypes::Ahead); // get on ahead side... could be back side
   if ( pGroup == nullptr )
   {
      return nullptr;
   }

   const CSplicedGirderData* pGirder = pGroup->GetGirder(gdrIdx);
   SegmentIndexType nSegments = pGirder->GetSegmentCount();
   for ( SegmentIndexType segIdx = 0; segIdx < nSegments-1; segIdx++ )
   {
      // NOTE: nSegments-1 because there is one less closure than segments
      // no need to check the right end of the last segment as there isn't a closure there)
      const CPrecastSegmentData* pSegment = pGirder->GetSegment(segIdx);
      const CClosureJointData* pClosure = pSegment->GetClosureJoint(pgsTypes::metEnd);
      if ( pClosure->GetPier() == this )
      {
         return pClosure;
      }
   }

   return nullptr;
}

bool CPierData2::HasSlabOffset() const
{
   // interior piers with segments that are continuous over them do not have slab offsets
   return (IsInteriorPier() && ::IsSegmentContinuousOverPier(m_SegmentConnectionType) ? false : true);
}

void CPierData2::SetSlabOffset(pgsTypes::PierFaceType face, Float64 slabOffset)
{
   m_SlabOffset[face] = slabOffset;
}

void CPierData2::SetSlabOffset(Float64 back, Float64 ahead)
{
   m_SlabOffset[pgsTypes::Back] = back;
   m_SlabOffset[pgsTypes::Ahead] = ahead;
}

Float64 CPierData2::GetSlabOffset(pgsTypes::PierFaceType face, bool bRawData) const
{
   // if this assert fires, there isn't a slab offset at this pier
   ATLASSERT( bRawData || HasSlabOffset() );

   if (bRawData || m_pBridgeDesc == nullptr || m_pBridgeDesc->GetSlabOffsetType() == pgsTypes::sotBearingLine)
   {
      return m_SlabOffset[face];
   }
   else if(m_pBridgeDesc->GetSlabOffsetType() == pgsTypes::sotBridge)
   {
      return m_pBridgeDesc->GetSlabOffset();
   }
   else
   {
      ATLASSERT(false); // should never get here
      // if slab offset type is sotSegment, we don't know which girder
      return m_SlabOffset[face];
   }
}

void CPierData2::GetSlabOffset(Float64* pBack, Float64* pAhead, bool bRawData) const
{
   *pBack = GetSlabOffset(pgsTypes::Back, bRawData);
   *pAhead = GetSlabOffset(pgsTypes::Ahead, bRawData);
}

pgsTypes::PierModelType CPierData2::GetPierModelType() const
{
   return m_PierModelType;
}

void CPierData2::SetPierModelType(pgsTypes::PierModelType modelType)
{
   m_PierModelType = modelType;
}

pgsTypes::PierLayoutType CPierData2::GetPierLayoutType() const
{
   return m_PierLayoutType;
}

void CPierData2::SetPierLayoutType(pgsTypes::PierLayoutType layoutType)
{
   m_PierLayoutType = layoutType;
}

void CPierData2::SetConcrete(const CConcreteMaterial& concrete)
{
   m_Concrete = concrete;
}

CConcreteMaterial& CPierData2::GetConcrete()
{
   return m_Concrete;
}

const CConcreteMaterial& CPierData2::GetConcrete() const
{
   return m_Concrete;
}

void CPierData2::SetTransverseOffset(ColumnIndexType refColumnIdx,Float64 offset,pgsTypes::OffsetMeasurementType offsetType)
{
   m_RefColumnIdx = refColumnIdx;
   m_TransverseOffset = offset;
   m_TransverseOffsetMeasurement = offsetType;
}

void CPierData2::GetTransverseOffset(ColumnIndexType* pRefColumnIdx,Float64* pOffset,pgsTypes::OffsetMeasurementType* pOffsetType) const
{
   *pRefColumnIdx = m_RefColumnIdx;
   *pOffset = m_TransverseOffset;
   *pOffsetType = m_TransverseOffsetMeasurement;
}

void CPierData2::SetXBeamDimensions(pgsTypes::SideType side,Float64 height,Float64 taperHeight,Float64 taperLength,Float64 endSlopeOffset)
{
   m_XBeamHeight[side]         = height;
   m_XBeamTaperHeight[side]    = taperHeight;
   m_XBeamTaperLength[side]    = taperLength;
   m_XBeamEndSlopeOffset[side] = endSlopeOffset;
}

void CPierData2::GetXBeamDimensions(pgsTypes::SideType side,Float64* pHeight,Float64* pTaperHeight,Float64* pTaperLength,Float64* pEndSlopeOffset) const
{
   *pHeight         = m_XBeamHeight[side];
   *pTaperHeight    = m_XBeamTaperHeight[side];
   *pTaperLength    = m_XBeamTaperLength[side];
   *pEndSlopeOffset = m_XBeamEndSlopeOffset[side];
}

void CPierData2::SetXBeamWidth(Float64 width)
{
   m_XBeamWidth = width;
}

Float64 CPierData2::GetXBeamWidth() const
{
   return m_XBeamWidth;
}

void CPierData2::SetXBeamOverhang(pgsTypes::SideType side,Float64 overhang)
{
   m_XBeamOverhang[side] = overhang;
}

void CPierData2::SetXBeamOverhangRadius(pgsTypes::SideType side,Float64 overhangRadius)
{
   m_XBeamOverhangRadius[side] = overhangRadius;
}

void CPierData2::SetXBeamOverhangs(Float64 leftOverhang,Float64 rightOverhang)
{
   m_XBeamOverhang[pgsTypes::stLeft]  = leftOverhang;
   m_XBeamOverhang[pgsTypes::stRight] = rightOverhang;
}

Float64 CPierData2::GetXBeamOverhang(pgsTypes::SideType side) const
{
   return m_XBeamOverhang[side];
}

Float64 CPierData2::GetXBeamOverhangRadius(pgsTypes::SideType side) const
{
   return m_XBeamOverhangRadius[side];
}

void CPierData2::GetXBeamOverhangs(Float64* pLeftOverhang,Float64* pRightOverhang) const
{
   *pLeftOverhang  = m_XBeamOverhang[pgsTypes::stLeft];
   *pRightOverhang = m_XBeamOverhang[pgsTypes::stRight];
}

Float64 CPierData2::GetXBeamLength() const
{
   Float64 L = 0;
   for (const auto& s : m_ColumnSpacing)
   {
      L += s;
   }
   L += (m_XBeamOverhang[pgsTypes::stLeft]-m_XBeamEndSlopeOffset[pgsTypes::stLeft]) + (m_XBeamOverhang[pgsTypes::stRight]-m_XBeamEndSlopeOffset[pgsTypes::stRight]);
   return L;
}

void CPierData2::SetColumnFixity(pgsTypes::ColumnLongitudinalBaseFixityType fixityType)
{
   m_ColumnFixity = fixityType;
}

pgsTypes::ColumnLongitudinalBaseFixityType CPierData2::GetColumnFixity() const
{
   return m_ColumnFixity;
}

void CPierData2::RemoveColumns()
{
   // erase all but the first column... must always have one column
   m_Columns.erase(m_Columns.begin()+1,m_Columns.end());
   m_ColumnSpacing.clear();
   ATLASSERT(m_Columns.size() == m_ColumnSpacing.size()+1);

   m_ScallopDepths.resize(1);
   m_ScallopRadii.clear();
}

void CPierData2::AddColumn(Float64 spacing,const CColumnData& columnData)
{
   m_ColumnSpacing.push_back(spacing);
   m_Columns.push_back(columnData);
   m_ScallopDepths.push_back(m_ScallopDepths.back());

   const Float64 radius = m_ScallopRadii.empty() ?
       WBFL::Units::ConvertToSysUnits(
           10.0, WBFL::Units::Measure::Feet) :
       m_ScallopRadii.back();

   m_ScallopRadii.push_back(radius);

   m_Columns.back().SetPier(this);
   ATLASSERT(m_Columns.size() == m_ColumnSpacing.size()+1);
}

void CPierData2::SetColumnSpacing(SpacingIndexType spaceIdx,Float64 spacing)
{
   ATLASSERT(spaceIdx < m_ColumnSpacing.size());
   m_ColumnSpacing[spaceIdx] = spacing;
}

void CPierData2::SetColumnData(ColumnIndexType colIdx,const CColumnData& columnData)
{
   ATLASSERT(colIdx < m_Columns.size());
   m_Columns[colIdx] = columnData;
   m_Columns[colIdx].SetPier(this);
}

void CPierData2::SetColumnScallopDepth(ColumnIndexType colIdx, Float64 depth)
{
   ATLASSERT(colIdx < m_ScallopDepths.size());
   m_ScallopDepths[colIdx] = depth;
}

Float64 CPierData2::GetColumnScallopDepth(ColumnIndexType colIdx) const
{
   ATLASSERT(colIdx < m_ScallopDepths.size());
   return m_ScallopDepths[colIdx];
}

void CPierData2::SetColumnScallopRadius(ColumnIndexType colIdx, Float64 radius)
{
   ATLASSERT(colIdx < m_ScallopRadii.size());
   m_ScallopRadii[colIdx] = radius;
}

Float64 CPierData2::GetColumnScallopRadius(ColumnIndexType colIdx) const
{
   ATLASSERT(colIdx < m_ScallopRadii.size());
   return m_ScallopRadii[colIdx];
}

void CPierData2::SetColumnCount(ColumnIndexType nColumns)
{
    ATLASSERT(nColumns >= 1);

    if (nColumns < m_Columns.size())
    {
        m_Columns.erase(
            m_Columns.begin() + nColumns,
            m_Columns.end());

        m_ColumnSpacing.resize(nColumns - 1);
    }
    else if (m_Columns.size() < nColumns)
    {
        ColumnIndexType nColumnsToAdd =
            nColumns - m_Columns.size();

        CColumnData column = m_Columns.back();

        Float64 spacing = m_ColumnSpacing.empty() ?
            WBFL::Units::ConvertToSysUnits(
                10.0, WBFL::Units::Measure::Feet) :
            m_ColumnSpacing.back();

        m_Columns.insert(
            m_Columns.end(), nColumnsToAdd, column);

        m_ColumnSpacing.insert(
            m_ColumnSpacing.end(), nColumnsToAdd, spacing);
    }

    // One scallop depth per column.
    Float64 depth = m_ScallopDepths.empty() ?
        WBFL::Units::ConvertToSysUnits(
            5.0, WBFL::Units::Measure::Feet) :
        m_ScallopDepths.back();

    m_ScallopDepths.resize(nColumns, depth);

    // One radius per interval between columns.
    Float64 radius = m_ScallopRadii.empty() ?
        WBFL::Units::ConvertToSysUnits(
            10.0, WBFL::Units::Measure::Feet) :
        m_ScallopRadii.back();

    m_ScallopRadii.resize(nColumns - 1, radius);

    ATLASSERT(m_Columns.size() ==
        m_ColumnSpacing.size() + 1);

    ATLASSERT(m_ScallopDepths.size() ==
        m_Columns.size());

    ATLASSERT(m_ScallopRadii.size() ==
        m_ColumnSpacing.size());
}


ColumnIndexType CPierData2::GetColumnCount() const
{
   ATLASSERT(m_Columns.size() == m_ColumnSpacing.size()+1);
   return m_Columns.size();
}

Float64 CPierData2::GetColumnSpacing(SpacingIndexType spaceIdx) const
{
   ATLASSERT(spaceIdx < m_ColumnSpacing.size());
   return m_ColumnSpacing[spaceIdx];
}

Float64 CPierData2::GetColumnSpacingWidth() const
{
   Float64 w = 0;
   for (const auto& s : m_ColumnSpacing)
   {
      w += s;
   }
   return w;
}

Float64 CPierData2::GetColumnSpacingWidthToColumn(ColumnIndexType colIdx) const
{
   Float64 w = 0;
   for ( ColumnIndexType idx = 0; idx < colIdx; idx++ )
   {
      w += m_ColumnSpacing[idx];
   }
   return w;
}

const CColumnData& CPierData2::GetColumnData(ColumnIndexType colIdx) const
{
   ATLASSERT(colIdx < m_Columns.size());
   return m_Columns[colIdx];
}


void CPierData2::SetPierPointData(PierPointIndexType ppIdx, const CPierPointData& pierPointData)
{
    ATLASSERT(ppIdx < m_PierPoints.size());
    m_PierPoints[ppIdx] = pierPointData;
    m_PierPoints[ppIdx].SetPier(this);
}

void CPierData2::SetPierPointCount(PierPointIndexType nPierPoints)
{
    if (nPierPoints < m_PierPoints.size())
    {
        m_PierPoints.erase(m_PierPoints.begin() + nPierPoints, m_PierPoints.end());
    }
    else if (m_PierPoints.size() < nPierPoints)
    {
        // the number of pier points is being increased... add pier points on the right side of the pier
        PierPointIndexType nPierPointsToAdd = nPierPoints - m_PierPoints.size();
        CPierPointData pp;
        if (!m_PierPoints.empty())
        {
            pp = m_PierPoints.back(); // right-most pier point
            Float64 spacing = WBFL::Units::ConvertToSysUnits(4.0, WBFL::Units::Measure::Feet);
            pp.Set_X(pp.Get_X() + spacing); // set the new pier point to be 4 feet to the right of the last pier point
        }
        m_PierPoints.insert(m_PierPoints.end(), nPierPointsToAdd, pp);
    }
}

const CPierPointData& CPierData2::GetPierPointData(PierPointIndexType ppIdx) const
{
    ATLASSERT(ppIdx < m_PierPoints.size());
    return m_PierPoints[ppIdx];
}

const std::vector<CPierPointData>& CPierData2::GetPierPointData() const
{
    return m_PierPoints;
}

PierPointIndexType CPierData2::GetPierPointCount() const
{
   return m_PierPoints.size();
}

void CPierData2::SetDiaphragmHeight(pgsTypes::PierFaceType pierFace,Float64 d)
{
   ATLASSERT(IsEqual(d, -1.0) || 0 <= d); // -1 means compute, otherwise must be greater than zone
   m_DiaphragmHeight[pierFace] = d;
}

Float64 CPierData2::GetDiaphragmHeight(pgsTypes::PierFaceType pierFace) const
{
   return m_DiaphragmHeight[pierFace];
}

void CPierData2::SetDiaphragmWidth(pgsTypes::PierFaceType pierFace,Float64 w)
{
   ATLASSERT(IsEqual(w, -1.0) || 0 <= w); // -1 means compute, otherwise must be greater than zone
   m_DiaphragmWidth[pierFace] = w;
}

Float64 CPierData2::GetDiaphragmWidth(pgsTypes::PierFaceType pierFace)const
{
   return m_DiaphragmWidth[pierFace];
}

ConnectionLibraryEntry::DiaphragmLoadType CPierData2::GetDiaphragmLoadType(pgsTypes::PierFaceType pierFace) const
{
   return m_DiaphragmLoadType[pierFace];
}

void CPierData2::SetDiaphragmLoadType(pgsTypes::PierFaceType pierFace,ConnectionLibraryEntry::DiaphragmLoadType type)
{
   m_DiaphragmLoadType[pierFace] = type;
   m_DiaphragmLoadLocation[pierFace] = 0.0;
}

Float64 CPierData2::GetDiaphragmLoadLocation(pgsTypes::PierFaceType pierFace) const
{
   return m_DiaphragmLoadLocation[pierFace];
}

void CPierData2::Validate(WBFL::System::ValidationReport& report) const
{
   using enum ConnectionLibraryEntry::EndDistanceMeasurementType;
   const auto connectionData = IsConnectionDataAvailable(); // it isn't used where girders are continuous over the pier

   for (auto face : { pgsTypes::Back, pgsTypes::Ahead })
   {
      if (GetSpan(face) == nullptr) continue; // the input for this side isn't used

      // The end distance can be measured from the bearing or from the pier. From the pier, an end distance longer than the
      // bearing offset puts the end of the girder in the span, past its bearing.
      const auto [endDistance, endMeasure] = GetGirderEndDistance(face, true);
      const auto [bearingOffset, bearingMeasure] = GetBearingOffset(face, true);
      const bool isUsed = connectionData == pcfBothFaces || connectionData == (face == pgsTypes::Back ? pcfBackOnly : pcfAheadOnly);
      if (isUsed && (endMeasure == FromPierAlongGirder || endMeasure == FromPierNormalToPier) && !::IsLE(endDistance, bearingOffset))
      {
         report.AddError(_T("PGS.Pier.EndDistance"), _T("The end distance must be less than or equal to the bearing offset when it is measured from the pier."), { {_T("end distance"), endDistance}, {_T("bearing offset"), bearingOffset} });
      }

      if (GetDiaphragmLoadType(face) == ConnectionLibraryEntry::DiaphragmLoadType::ApplyAtSpecifiedLocation)
      {
         WBFL::System::RequireZeroOrMore(report, GetDiaphragmLoadLocation(face), _T("PGS.Pier.DiaphragmLocation"), _T("The distance from the bearing to the diaphragm"));
      }
   }

   if (IsBoundaryPier())
   {
      const auto types = m_pBridgeDesc->GetBoundaryConditionTypes(GetIndex());
      if (std::find(types.begin(), types.end(), GetBoundaryConditionType()) == types.end())
      {
         report.AddError(_T("PGS.Pier.BoundaryCondition"), _T("The boundary condition can't be used at this pier."));
      }
   }
   else
   {
      const auto types = m_pBridgeDesc->GetPierSegmentConnectionTypes(GetIndex());
      if (std::find(types.begin(), types.end(), GetSegmentConnectionType()) == types.end())
      {
         report.AddError(_T("PGS.Pier.SegmentConnection"), _T("The connection of the segments can't be used at this pier."));
      }
   }
}

void CPierData2::SetDiaphragmLoadLocation(pgsTypes::PierFaceType pierFace,Float64 loc)
{
   m_DiaphragmLoadLocation[pierFace] = loc;
}

Float64 CPierData2::GetLLDFNegMoment(GirderIndexType gdrIdx, pgsTypes::LimitState ls) const
{
   LLDF& rlldf = GetLLDF(gdrIdx);

   return rlldf.gM[ls == pgsTypes::FatigueI ? 1 : 0];
}

void CPierData2::SetLLDFNegMoment(GirderIndexType gdrIdx, pgsTypes::LimitState ls, Float64 gM)
{
   LLDF& rlldf = GetLLDF(gdrIdx);

   rlldf.gM[ls == pgsTypes::FatigueI ? 1 : 0] = gM;
}

void CPierData2::SetLLDFNegMoment(pgsTypes::GirderLocation gdrloc, pgsTypes::LimitState ls, Float64 gM)
{
   GirderIndexType ngdrs = GetLldfGirderCount();
   if (ngdrs>2 && gdrloc==pgsTypes::Interior)
   {
      for (GirderIndexType ig=1; ig<ngdrs-1; ig++)
      {
         SetLLDFNegMoment(ig,ls,gM);
      }
   }
   else if (gdrloc==pgsTypes::Exterior)
   {
      SetLLDFNegMoment(0,ls,gM);
      SetLLDFNegMoment(ngdrs-1,ls,gM);
   }
}

bool CPierData2::IsContinuousConnection() const
{
   if ( IsInteriorPier() )
   {
      return true; // connection is always continuous/integral at interior piers
   }
   else
   {
      ATLASSERT(IsBoundaryPier());
      if ( m_BoundaryConditionType == pgsTypes::bctContinuousAfterDeck ||
           m_BoundaryConditionType == pgsTypes::bctContinuousBeforeDeck ||
           m_BoundaryConditionType == pgsTypes::bctIntegralAfterDeck ||
           m_BoundaryConditionType == pgsTypes::bctIntegralBeforeDeck )
      {
         return true;
      }
      else
      {
         return false;
      }
   }
}

bool CPierData2::IsContinuous() const
{
   if ( IsInteriorPier() )
   {
      return (m_SegmentConnectionType == pgsTypes::psctContinousClosureJoint || m_SegmentConnectionType == pgsTypes::psctContinuousSegment);
   }
   else
   {
      return (m_BoundaryConditionType == pgsTypes::bctContinuousBeforeDeck || m_BoundaryConditionType == pgsTypes::bctContinuousAfterDeck);
   }
}

void CPierData2::IsIntegral(bool* pbLeft,bool* pbRight) const
{
   if ( IsInteriorPier() )
   {
      if (m_SegmentConnectionType == pgsTypes::psctIntegralClosureJoint || m_SegmentConnectionType == pgsTypes::psctIntegralSegment)
      {
         *pbLeft  = true;
         *pbRight = true;
      }
      else
      {
         *pbLeft  = false;
         *pbRight = false;
      }
   }
   else
   {
      if (m_BoundaryConditionType == pgsTypes::bctIntegralBeforeDeck || m_BoundaryConditionType == pgsTypes::bctIntegralAfterDeck)
      {
         *pbLeft  = true;
         *pbRight = true;
      }
      else
      {
         *pbLeft  = m_BoundaryConditionType == pgsTypes::bctIntegralAfterDeckHingeAhead || m_BoundaryConditionType == pgsTypes::bctIntegralBeforeDeckHingeAhead;
         *pbRight = m_BoundaryConditionType == pgsTypes::bctIntegralAfterDeckHingeBack  || m_BoundaryConditionType == pgsTypes::bctIntegralBeforeDeckHingeBack;
      }
   }
}

bool CPierData2::HasBearings(pgsTypes::PierFaceType face) const
{
   if (IsBoundaryPier())
   {
      return !IsContinuousBoundaryCondition(face, m_BoundaryConditionType);
   }

   // A continuous segment can rest on bearings (for example, at a hammerhead
   // pier). Closure joints and integral segments do not have permanent bearings.
   return m_SegmentConnectionType == pgsTypes::psctContinuousSegment;
}

bool CPierData2::IsAbutment() const
{
   return (m_pPrevSpan == nullptr || m_pNextSpan == nullptr) ? true : false;
}

bool CPierData2::IsPier() const
{
   return !IsAbutment();
}

bool CPierData2::IsInteriorPier() const
{
   // If the girder group on both sides of the pier is the same, then this pier
   // is interior to the group.
   const CGirderGroupData* pPrevGroup = GetPrevGirderGroup();
   const CGirderGroupData* pNextGroup = GetNextGirderGroup();
   if ( pPrevGroup == nullptr && pNextGroup == nullptr )
   {
      return false;
   }

   return (pPrevGroup == pNextGroup ? true : false);
}

bool CPierData2::IsBoundaryPier() const
{
   return !IsInteriorPier();
}

bool CPierData2::HasSpacing() const
{
   // use this version for all cases except when loading the file

   // there is spacing data at a pier if it
   if ( ::IsBridgeSpacing(m_pBridgeDesc->GetGirderSpacingType()) )
   {
      return false; // spacing data is at the bridge level
   }
   else
   {
      // spacing data is at the ends of segments, which is at the piers and temporary supports
      // there is spacing data if this is a boundary pier or if this is an interior pier and there is a closure joint
      return ( IsBoundaryPier() || (IsInteriorPier() && GetClosureJoint(0) != nullptr) ) ? true : false;
   }
}

bool CPierData2::HasSpacing(bool bIsBoundaryPier) const
{
   // use this version when loading the file

   if ( ::IsBridgeSpacing(m_pBridgeDesc->GetGirderSpacingType()) )
   {
      return false; // spacing data is at the bridge level
   }
   else
   {
      return ( bIsBoundaryPier || 
                  (m_SegmentConnectionType == pgsTypes::psctContinousClosureJoint || m_SegmentConnectionType == pgsTypes::psctIntegralClosureJoint)
         ) ? true : false;
   }
}

CPierData2::LLDF& CPierData2::GetLLDF(GirderIndexType igs) const
{
   // First: Compare size of our collection with current number of girders and resize if they don't match
   GirderIndexType nGirders = GetLldfGirderCount();
   ATLASSERT(0 < nGirders);

   GirderIndexType nLLDF = m_LLDFs.size();

   if (m_bDistributionFactorsFromOlderVersion)
   {
      // data loaded from older versions should be loaded into first two entries
      if(nLLDF == 2)
      {
         LLDF exterior = m_LLDFs[0];
         LLDF interior = m_LLDFs[1];
         for (GirderIndexType gdrIdx = 2; gdrIdx < nGirders; gdrIdx++)
         {
            if (gdrIdx != nGirders-1)
            {
               m_LLDFs.push_back(interior);
            }
            else
            {
               m_LLDFs.push_back(exterior);
            }
         }

         m_bDistributionFactorsFromOlderVersion = false;
         nLLDF = nGirders;
      }
      else if ( nLLDF == 1 )
      {
         // single girder bridge
         m_bDistributionFactorsFromOlderVersion = false;
      }
      else
      {
         ATLASSERT(false); // something when wrong
      }
   }

   if (nLLDF == 0)
   {
      m_LLDFs.resize(nGirders);
   }
   else if (nLLDF < nGirders)
   {
      // More girders than factors - move exterior to last girder and use last interior for new interiors
      LLDF exterior = m_LLDFs.back();
      GirderIndexType inter_idx = (nGirders == 1 ? 0 : nGirders-2); // one-girder bridges could otherwise give us trouble
      LLDF interior = m_LLDFs[inter_idx];

      m_LLDFs[nLLDF-1] = interior;
      for (IndexType i = nLLDF; i < nGirders; i++)
      {
         if (i != nGirders-1)
         {
            m_LLDFs.push_back(interior);
         }
         else
         {
            m_LLDFs.push_back(exterior);
         }
      }
    }
   else if (nGirders < nLLDF)
   {
      // more factors than girders - truncate, then move last exterior to end
      LLDF exterior = m_LLDFs.back();
      m_LLDFs.resize(nGirders);
      m_LLDFs.back() = exterior;
   }

   // Next: let's deal with retrieval
   if (igs < 0)
   {
      ATLASSERT(false); // problemo in calling routine - let's not crash
      return m_LLDFs.front();
   }
   else if (nGirders <= igs)
   {
      ATLASSERT(false); // problemo in calling routine - let's not crash
      return m_LLDFs.back();
   }
   else
   {
      return m_LLDFs[igs];
   }
}

GirderIndexType CPierData2::GetLldfGirderCount() const
{
   GirderIndexType nGirdersAhead(0), nGirdersBack(0);

   const CSpanData2* pAhead = GetSpan(pgsTypes::Ahead);
   if ( pAhead )
   {
      const CGirderGroupData* pGroup = pAhead->GetBridgeDescription()->GetGirderGroup(pAhead);
      nGirdersAhead = pGroup->GetGirderCount();
   }

   const CSpanData2* pBack = GetSpan(pgsTypes::Back);
   if ( pBack )
   {
      const CGirderGroupData* pGroup = pBack->GetBridgeDescription()->GetGirderGroup(pBack);
      nGirdersBack = pGroup->GetGirderCount();
   }

   if (pBack == nullptr && pAhead == nullptr)
   {
      ATLASSERT(false); // function called before bridge tied together - no good
      return 0;
   }
   else
   {
      return Max(nGirdersAhead, nGirdersBack);
   }
}

void CPierData2::LoadOldPierData(Float64 version,WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress,const std::_tstring& strUnitName)
{
   // Input is in an old format (the format is ConnectionLibraryEntryuper before version 3.0 when we added ConnectionLibraryEntryplice)
   // Use the old pier data object to load the data

   const bool bPierDataUnit = pStrLoad->BeginUnit(_T("PierData"));

   CPierData pd;
   pd.Load(version,pStrLoad,pProgress,strUnitName);

   if ( bPierDataUnit )
   {
      pStrLoad->EndUnit(); // PierData
   }

   // The data was loaded correctly, now convert the old data into the proper format for this class
   SetPierData(&pd);
}

void CPierData2::SetPierData(CPierData* pPier)
{
   ATLASSERT(pPier->GetPierIndex() == m_PierIdx );

   SetOrientation(pPier->m_strOrientation.c_str());
   SetStation(pPier->m_Station);
   SetBoundaryConditionType(pPier->m_ConnectionType);
   //SetSegmentConnectionType(pPier->m_SegmentConnectionType);

   SetGirderEndDistance(pgsTypes::Back, pPier->m_GirderEndDistance[pgsTypes::Back], pPier->m_EndDistanceMeasurementType[pgsTypes::Back]);
   SetGirderEndDistance(pgsTypes::Ahead,pPier->m_GirderEndDistance[pgsTypes::Ahead],pPier->m_EndDistanceMeasurementType[pgsTypes::Ahead]);
   
   SetBearingOffset(pgsTypes::Back, pPier->m_GirderBearingOffset[pgsTypes::Back], pPier->m_BearingOffsetMeasurementType[pgsTypes::Back]);
   SetBearingOffset(pgsTypes::Ahead,pPier->m_GirderBearingOffset[pgsTypes::Ahead],pPier->m_BearingOffsetMeasurementType[pgsTypes::Ahead]);

   m_BearingData[pgsTypes::Back].clear();
   m_BearingData[pgsTypes::Ahead].clear();

   // older data only had support width (which is now bearing length)
   ATLASSERT(m_pBridgeDesc==nullptr || m_pBridgeDesc->GetBearingType()==pgsTypes::brtPier);
   CBearingData2 bd;
   bd.Length = pPier->m_SupportWidth[pgsTypes::Back];
   m_BearingData[pgsTypes::Back].push_back(bd);
   bd.Length = pPier->m_SupportWidth[pgsTypes::Ahead];
   m_BearingData[pgsTypes::Ahead].push_back(bd);

   SetDiaphragmHeight(pgsTypes::Back,pPier->m_DiaphragmHeight[pgsTypes::Back]);
   SetDiaphragmWidth(pgsTypes::Back,pPier->m_DiaphragmWidth[pgsTypes::Back]);
   SetDiaphragmLoadType(pgsTypes::Back,pPier->m_DiaphragmLoadType[pgsTypes::Back]);
   SetDiaphragmLoadLocation(pgsTypes::Back,pPier->m_DiaphragmLoadLocation[pgsTypes::Back]);

   SetDiaphragmHeight(pgsTypes::Ahead,pPier->m_DiaphragmHeight[pgsTypes::Ahead]);
   SetDiaphragmWidth(pgsTypes::Ahead,pPier->m_DiaphragmWidth[pgsTypes::Ahead]);
   SetDiaphragmLoadType(pgsTypes::Ahead,pPier->m_DiaphragmLoadType[pgsTypes::Ahead]);
   SetDiaphragmLoadLocation(pgsTypes::Ahead,pPier->m_DiaphragmLoadLocation[pgsTypes::Ahead]);

   std::vector<CPierData::LLDF>::iterator iter(pPier->m_LLDFs.begin());
   std::vector<CPierData::LLDF>::iterator iterEnd(pPier->m_LLDFs.end());
   for ( ; iter != iterEnd; iter++ )
   {
      CPierData::LLDF lldf = *iter;
      CPierData2::LLDF lldf2;
      lldf2.gM[0] = lldf.gM[0];
      lldf2.gM[1] = lldf.gM[1];

      m_LLDFs.push_back(lldf2);
   }

   m_bDistributionFactorsFromOlderVersion = pPier->m_DistributionFactorsFromOlderVersion;
}

void CPierData2::ValidateBoundaryConditionType()
{
   // make sure the connection type is valid
   std::vector<pgsTypes::BoundaryConditionType> vConnectionTypes = m_pBridgeDesc->GetBoundaryConditionTypes(m_PierIdx);
   std::vector<pgsTypes::BoundaryConditionType>::iterator found = std::find(vConnectionTypes.begin(),vConnectionTypes.end(),m_BoundaryConditionType);
   if ( found == vConnectionTypes.end() )
   {
      // the current connection type isn't valid... updated it
      m_BoundaryConditionType = vConnectionTypes.front();
   }
}

#if defined _DEBUG
void CPierData2::AssertValid() const
{
   // Girder spacing is either attached to this pier or nothing
   // can't be attached to temporary support
   ATLASSERT(m_GirderSpacing[pgsTypes::Back].GetTemporarySupport()  == nullptr);
   ATLASSERT(m_GirderSpacing[pgsTypes::Ahead].GetTemporarySupport() == nullptr);

   // Spacing owned by this pier must reference this pier
   ATLASSERT(m_GirderSpacing[pgsTypes::Back].GetPier()  == this);
   ATLASSERT(m_GirderSpacing[pgsTypes::Ahead].GetPier() == this);

   // must also be attached to the same bridge
   ATLASSERT(m_GirderSpacing[pgsTypes::Back].GetPier()->GetBridgeDescription()  == m_pBridgeDesc);
   ATLASSERT(m_GirderSpacing[pgsTypes::Ahead].GetPier()->GetBridgeDescription() == m_pBridgeDesc);

   // check pointers
   if ( m_pBridgeDesc )
   {
      if ( m_pPrevSpan )
      {
         _ASSERT(m_pPrevSpan->GetNextPier() == this);
      }

      if ( m_pNextSpan )
      {
         _ASSERT(m_pNextSpan->GetPrevPier() == this );
      }
   }
   else
   {
      _ASSERT(m_pPrevSpan == nullptr);
      _ASSERT(m_pNextSpan == nullptr);
   }
}
#endif
