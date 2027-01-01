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
#include "TxDOTOptionalDesignData.h"

#include <Units\Convert.h>
#include <WbflAtlExt.h>
#include <limits>
#include <System\XStructuredLoad.h>


/****************************************************************************
CLASS
   CTxDOTOptionalDesignData
****************************************************************************/

////////////////////////// PUBLIC     ///////////////////////////////////////

//======================== LIFECYCLE  =======================================
CTxDOTOptionalDesignData::CTxDOTOptionalDesignData():
m_OriginalDesignGirderData(this),
m_PrecasterDesignGirderData(this)
{
   ResetData();
}

CTxDOTOptionalDesignData::~CTxDOTOptionalDesignData()
{
}

///////////////////////////////////////////////////////
// Resets all data to default values
void CTxDOTOptionalDesignData::ResetData()
{
   m_GirderEntryName.Empty();
   m_LeftConnectionEntryName.Empty();
   m_RightConnectionEntryName.Empty();
   m_PGSuperFileName.Empty();
   m_GirderConcreteUnitWeight = WBFL::Units::ConvertToSysUnits(150.0, WBFL::Units::Measure::LbfPerFeet3);

   m_Bridge.Empty();
   m_BridgeID.Empty();
   m_JobNumber.Empty();
   m_Engineer.Empty();
   m_Company.Empty();
   m_Comments.Empty();

   m_SpanNo.Empty();
   m_BeamNo.Empty();

   m_BeamType.Empty();

   // Set all floats to infinity
   m_BeamSpacing = Float64_Inf;
   m_SpanLength = Float64_Inf;
   m_SlabThickness = Float64_Inf;
   m_RelativeHumidity = Float64_Inf;
   m_LldfMoment = Float64_Inf;
   m_LldfShear = Float64_Inf;

   m_EcSlab = WBFL::Units::ConvertToSysUnits(5000.0, WBFL::Units::Measure::KSI);
   m_EcBeam = m_EcSlab;
   m_FcSlab = WBFL::Units::ConvertToSysUnits(4.0, WBFL::Units::Measure::KSI);

   m_Ft = Float64_Inf;
   m_Fb = Float64_Inf;
   m_Mu = Float64_Inf;

   m_WNonCompDc = 0.0;
   m_WCompDc    = 0.0;
   m_WCompDw    = 0.0;

   m_SelectedProjectCriteriaLibrary.Empty();

   m_OriginalDesignGirderData.ResetData();
   m_PrecasterDesignGirderData.ResetData();
}

void CTxDOTOptionalDesignData::ResetStrandNoData()
{
   m_OriginalDesignGirderData.ResetStrandNoData();
   m_PrecasterDesignGirderData.ResetStrandNoData();
}

void CTxDOTOptionalDesignData::Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress)
{
   pStrSave->BeginUnit(_T("TxDOTOptionalGirderData"),2.0);

   // Template Data
   pStrSave->BeginUnit(_T("TemplateData"),2.0);
   pStrSave->Property(_T("GirderEntryName"), m_GirderEntryName);
   pStrSave->Property(_T("LeftConnectionEntryName"), m_LeftConnectionEntryName);
   pStrSave->Property(_T("RightConnectionEntryName"), m_RightConnectionEntryName);
   pStrSave->Property(_T("PGSuperFileName"), m_PGSuperFileName);
   pStrSave->Property(_T("GirderConcreteUnitWeight"), m_GirderConcreteUnitWeight);
   pStrSave->EndUnit();

   // Version: 2.0 - Added UseHigherCompressionAllowable
   //          3.0 - Changed UseHigherCompressionAllowable to SelectedProjectCriteriaLibrary
   pStrSave->BeginUnit(_T("BridgeInputData"),3.0);
   pStrSave->Property(_T("Bridge"), m_Bridge);
   pStrSave->Property(_T("BridgeID"), m_BridgeID);
   pStrSave->Property(_T("JobNumber"), m_JobNumber);
   pStrSave->Property(_T("Engineer"), m_Engineer);
   pStrSave->Property(_T("Company"), m_Company);
   pStrSave->Property(_T("Comments"), m_Comments);

   pStrSave->Property(_T("SpanNo"), m_SpanNo);
   pStrSave->Property(_T("BeamNo"), m_BeamNo);
   pStrSave->Property(_T("BeamType"), m_BeamType);
   pStrSave->Property(_T("BeamSpacing"), m_BeamSpacing);
   pStrSave->Property(_T("SpanLength"), m_SpanLength);
   pStrSave->Property(_T("SlabThickness"), m_SlabThickness);

   pStrSave->Property(_T("RelativeHumidity"), m_RelativeHumidity);
   pStrSave->Property(_T("LldfMoment"), m_LldfMoment);
   pStrSave->Property(_T("LldfShear"), m_LldfShear);
   pStrSave->Property(_T("EcSlab"), m_EcSlab);
   pStrSave->Property(_T("EcBeam"), m_EcBeam);
   pStrSave->Property(_T("FcSlab"), m_FcSlab);

   pStrSave->Property(_T("Ft"), m_Ft);
   pStrSave->Property(_T("Fb"), m_Fb);
   pStrSave->Property(_T("Mu"), m_Mu);
   pStrSave->Property(_T("WNonCompDc"), m_WNonCompDc);
   pStrSave->Property(_T("WCompDc"), m_WCompDc);
   pStrSave->Property(_T("WCompDw"), m_WCompDw);

   pStrSave->Property(_T("SelectedProjectCriteriaLibrary"), m_SelectedProjectCriteriaLibrary);

   pStrSave->EndUnit(); // BridgeInputData

   pStrSave->BeginUnit(_T("OriginalDesignGirderData"),1.0);
   m_OriginalDesignGirderData.Save(pStrSave, pProgress);
   pStrSave->EndUnit();

   pStrSave->BeginUnit(_T("PrecasterDesignGirderData"),1.0);
   m_PrecasterDesignGirderData.Save(pStrSave, pProgress);
   pStrSave->EndUnit();

   pStrSave->EndUnit();
}

void CTxDOTOptionalDesignData::Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress)
{
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("TxDOTOptionalGirderData"));
   Float64 version = pStrLoad->GetVersion();

   // Template Data
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("TemplateData"));

   Float64 lvers = pStrLoad->GetVersion();


   m_GirderEntryName = WBFL::System::Read<std::_tstring>(pStrLoad, _T("GirderEntryName")).c_str();

   m_LeftConnectionEntryName = WBFL::System::Read<std::_tstring>(pStrLoad, _T("LeftConnectionEntryName")).c_str();

   m_RightConnectionEntryName = WBFL::System::Read<std::_tstring>(pStrLoad, _T("RightConnectionEntryName")).c_str();

   m_PGSuperFileName = WBFL::System::Read<std::_tstring>(pStrLoad, _T("PGSuperFileName")).c_str();

   if (1.0 < lvers)
   {
      m_GirderConcreteUnitWeight = WBFL::System::Read<Float64>(pStrLoad, _T("GirderConcreteUnitWeight"));
   }

   pStrLoad->EndUnit(); // end TemplateData

   // Bridge Input Data
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("BridgeInputData"));

   Float64 brgversion = pStrLoad->GetVersion();

   m_Bridge = WBFL::System::Read<std::_tstring>(pStrLoad, _T("Bridge")).c_str();

   m_BridgeID = WBFL::System::Read<std::_tstring>(pStrLoad, _T("BridgeID")).c_str();

   m_JobNumber = WBFL::System::Read<std::_tstring>(pStrLoad, _T("JobNumber")).c_str();

   m_Engineer = WBFL::System::Read<std::_tstring>(pStrLoad, _T("Engineer")).c_str();

   m_Company = WBFL::System::Read<std::_tstring>(pStrLoad, _T("Company")).c_str();

   m_Comments = WBFL::System::Read<std::_tstring>(pStrLoad, _T("Comments")).c_str();

   m_SpanNo = WBFL::System::Read<std::_tstring>(pStrLoad, _T("SpanNo")).c_str();

   m_BeamNo = WBFL::System::Read<std::_tstring>(pStrLoad, _T("BeamNo")).c_str();

   m_BeamType = WBFL::System::Read<std::_tstring>(pStrLoad, _T("BeamType")).c_str();
   
   m_BeamSpacing = WBFL::System::Read<Float64>(pStrLoad, _T("BeamSpacing"));
   
   m_SpanLength = WBFL::System::Read<Float64>(pStrLoad, _T("SpanLength"));
   
   m_SlabThickness = WBFL::System::Read<Float64>(pStrLoad, _T("SlabThickness"));

   m_RelativeHumidity = WBFL::System::Read<Float64>(pStrLoad, _T("RelativeHumidity"));

   m_LldfMoment = WBFL::System::Read<Float64>(pStrLoad, _T("LldfMoment"));

   m_LldfShear = WBFL::System::Read<Float64>(pStrLoad, _T("LldfShear"));

   m_EcSlab = WBFL::System::Read<Float64>(pStrLoad, _T("EcSlab"));

   m_EcBeam = WBFL::System::Read<Float64>(pStrLoad, _T("EcBeam"));

   m_FcSlab = WBFL::System::Read<Float64>(pStrLoad, _T("FcSlab"));

   m_Ft = WBFL::System::Read<Float64>(pStrLoad, _T("Ft"));

   m_Fb = WBFL::System::Read<Float64>(pStrLoad, _T("Fb"));

   m_Mu = WBFL::System::Read<Float64>(pStrLoad, _T("Mu"));

   m_WNonCompDc = WBFL::System::Read<Float64>(pStrLoad, _T("WNonCompDc"));

   m_WCompDc = WBFL::System::Read<Float64>(pStrLoad, _T("WCompDc"));

   m_WCompDw = WBFL::System::Read<Float64>(pStrLoad, _T("WCompDw"));

   if (brgversion < 3.0)
   {
      bool useHigherCompressionAllowable(false);

      if (brgversion > 1.0)
      {
         useHigherCompressionAllowable = WBFL::System::Read<bool>(pStrLoad, _T("UseHigherCompressionAllowable"));
      }

      // Default names for project criteria with 0.60f'ci and 0.65f'ci release stress limits
      // This is for older files before the project criteria was selectable and an option was
      // provided to increase the allowable.
      const LPCTSTR sProjectCriteria_060=_T("TxDOT 2008");
      const LPCTSTR sProjectCriteria_065=_T("TxDOT 2010");

      m_SelectedProjectCriteriaLibrary = useHigherCompressionAllowable ? sProjectCriteria_065 : sProjectCriteria_060;
   }
   else
   {
      m_SelectedProjectCriteriaLibrary = WBFL::System::Read<std::_tstring>(pStrLoad, _T("SelectedProjectCriteriaLibrary")).c_str();
   }

   pStrLoad->EndUnit(); // end BridgeInputData

   // Girder Data
   WBFL::System::BeginRequiredUnit(pStrLoad, _T("OriginalDesignGirderData"));
   m_OriginalDesignGirderData.Load(pStrLoad, pProgress);
   pStrLoad->EndUnit();

   WBFL::System::BeginRequiredUnit(pStrLoad, _T("PrecasterDesignGirderData"));
   m_PrecasterDesignGirderData.Load(pStrLoad, pProgress);
   pStrLoad->EndUnit();

   // last unit - fires an error if this is called...?
   // 
   //pStrLoad->EndUnit(); // end TxDOTOptionalGirderData
}


void CTxDOTOptionalDesignData::SetGirderEntryName(const CString& value)
{
   if (value != m_GirderEntryName)
   {
      m_GirderEntryName = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

CString CTxDOTOptionalDesignData::GetGirderEntryName()
{
   return m_GirderEntryName;
}

void CTxDOTOptionalDesignData::SetLeftConnectionEntryName(const CString& value)
{
   if (value != m_LeftConnectionEntryName)
   {
      m_LeftConnectionEntryName = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

CString CTxDOTOptionalDesignData::GetLeftConnectionEntryName()
{
   return m_LeftConnectionEntryName;
}

void CTxDOTOptionalDesignData::SetRightConnectionEntryName(const CString& value)
{
   if (value != m_RightConnectionEntryName)
   {
      m_RightConnectionEntryName = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

CString CTxDOTOptionalDesignData::GetRightConnectionEntryName()
{
   return m_RightConnectionEntryName;
}

void CTxDOTOptionalDesignData::SetPGSuperFileName(const CString& value)
{
   if (value != m_PGSuperFileName)
   {
      m_PGSuperFileName = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

CString CTxDOTOptionalDesignData::GetPGSuperFileName()
{
   return m_PGSuperFileName;
}

void CTxDOTOptionalDesignData::SetGirderConcreteUnitWeight(Float64 uw)
{
   if (uw != m_GirderConcreteUnitWeight)
   {
      m_GirderConcreteUnitWeight = uw;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetGirderConcreteUnitWeight()
{
   return m_GirderConcreteUnitWeight;
}

// Bridge Input Data

void CTxDOTOptionalDesignData::SetBridge(const CString& value)
{
   if (value != m_Bridge)
   {
      m_Bridge = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

CString CTxDOTOptionalDesignData::GetBridge() const
{
   return m_Bridge;
}

void CTxDOTOptionalDesignData::SetBridgeID(const CString& value)
{
   if (value != m_BridgeID)
   {
      m_BridgeID = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

CString CTxDOTOptionalDesignData::GetBridgeID() const
{
   return m_BridgeID;
}

void CTxDOTOptionalDesignData::SetJobNumber(const CString& value)
{
   if (value != m_JobNumber)
   {
      m_JobNumber = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

CString CTxDOTOptionalDesignData::GetJobNumber() const
{
   return m_JobNumber;
}

CString CTxDOTOptionalDesignData::GetEngineer() const
{
   return m_Engineer;
}

void CTxDOTOptionalDesignData::SetEngineer(const CString& value)
{
   if (value != m_Engineer)
   {
      m_Engineer = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

void CTxDOTOptionalDesignData::SetCompany(const CString& value)
{
   if (value != m_Company)
   {
      m_Company = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

CString CTxDOTOptionalDesignData::GetCompany() const
{
   return m_Company;
}

void CTxDOTOptionalDesignData::SetComments(const CString& value)
{
   if (value != m_Comments)
   {
      m_Comments = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

CString CTxDOTOptionalDesignData::GetComments() const
{
   return m_Comments;
}

void CTxDOTOptionalDesignData::SetSpanNo(const CString& value)
{
   if (value != m_SpanNo)
   {
      m_SpanNo = value;
      FireChanged(ITxDataObserver::ctLocal);
   }
}

CString CTxDOTOptionalDesignData::GetSpanNo() const
{
   return m_SpanNo;
}

void CTxDOTOptionalDesignData::SetBeamNo(const CString& value)
{
   if (value != m_BeamNo)
   {
      m_BeamNo = value;
      FireChanged(ITxDataObserver::ctLocal);
   }
}

CString CTxDOTOptionalDesignData::GetBeamNo() const
{
   return m_BeamNo;
}

void CTxDOTOptionalDesignData::SetBeamType(const CString& value, bool doFire)
{
   if (value != m_BeamType)
   {
      m_BeamType = value;

      if (doFire)
         FireChanged(ITxDataObserver::ctTemplateFile); // could affect template
   }
}

CString CTxDOTOptionalDesignData::GetBeamType() const
{
   return m_BeamType;
}

void CTxDOTOptionalDesignData::SetBeamSpacing(Float64 value)
{
   if (value != m_BeamSpacing)
   {
      m_BeamSpacing = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetBeamSpacing() const
{
   return m_BeamSpacing;
}

void CTxDOTOptionalDesignData::SetSpanLength(Float64 value)
{
   if (value != m_SpanLength)
   {
      m_SpanLength = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetSpanLength() const
{
   return m_SpanLength;
}

void CTxDOTOptionalDesignData::SetSlabThickness(Float64 value)
{
   if (value != m_SlabThickness)
   {
      m_SlabThickness = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetSlabThickness() const
{
   return m_SlabThickness;
}

void CTxDOTOptionalDesignData::SetRelativeHumidity(Float64 value)
{
   if (value != m_RelativeHumidity)
   {
      m_RelativeHumidity = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetRelativeHumidity() const
{
   return m_RelativeHumidity;
}

void CTxDOTOptionalDesignData::SetLldfMoment(Float64 value)
{
   if (value != m_LldfMoment)
   {
      m_LldfMoment = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetLldfMoment() const
{
   return m_LldfMoment;
}

void CTxDOTOptionalDesignData::SetLldfShear(Float64 value)
{
   if (value != m_LldfShear)
   {
      m_LldfShear = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetLldfShear() const
{
   return m_LldfShear;
}

void CTxDOTOptionalDesignData::SetEcSlab(Float64 value)
{
   if (value != m_EcSlab)
   {
      m_EcSlab = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetEcSlab() const
{
   return m_EcSlab;
}

void CTxDOTOptionalDesignData::SetEcBeam(Float64 value)
{
   if (value != m_EcBeam)
   {
      m_EcBeam = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetEcBeam() const
{
   return m_EcBeam;
}

void CTxDOTOptionalDesignData::SetFcSlab(Float64 value)
{
   if (value != m_FcSlab)
   {
      m_FcSlab = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetFcSlab() const
{
   return m_FcSlab;
}

void CTxDOTOptionalDesignData::SetFt(Float64 value)
{
   if (value != m_Ft)
   {
      m_Ft = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetFt() const
{
   return m_Ft;
}

void CTxDOTOptionalDesignData::SetFb(Float64 value)
{
   if (value != m_Fb)
   {
      m_Fb = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetFb() const
{
   return m_Fb;
}

void CTxDOTOptionalDesignData::SetMu(Float64 value)
{
   if (value != m_Mu)
   {
      m_Mu = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetMu() const
{
   return m_Mu;
}

void CTxDOTOptionalDesignData::SetWNonCompDc(Float64 value)
{
   if (value != m_WNonCompDc)
   {
      m_WNonCompDc = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetWNonCompDc() const
{
   return m_WNonCompDc;
}

void CTxDOTOptionalDesignData::SetWCompDc(Float64 value)
{
   if (value != m_WCompDc)
   {
      m_WCompDc = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetWCompDc() const
{
   return m_WCompDc;
}

void CTxDOTOptionalDesignData::SetWCompDw(Float64 value)
{
   if (value != m_WCompDw)
   {
      m_WCompDw = value;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

Float64 CTxDOTOptionalDesignData::GetWCompDw() const
{
   return m_WCompDw;
}

void CTxDOTOptionalDesignData::SetSelectedProjectCriteriaLibrary(const CString& val)
{
   if (val != m_SelectedProjectCriteriaLibrary)
   {
      m_SelectedProjectCriteriaLibrary = val;
      FireChanged(ITxDataObserver::ctPGSuper);
   }
}

CString CTxDOTOptionalDesignData::GetSelectedProjectCriteriaLibrary() const
{
   return m_SelectedProjectCriteriaLibrary;
}

CTxDOTOptionalDesignGirderData* CTxDOTOptionalDesignData::GetOriginalDesignGirderData()
{
   return &m_OriginalDesignGirderData;
}

const CTxDOTOptionalDesignGirderData* CTxDOTOptionalDesignData::GetOriginalDesignGirderData() const
{
   return &m_OriginalDesignGirderData;
}


CTxDOTOptionalDesignGirderData* CTxDOTOptionalDesignData::GetPrecasterDesignGirderData()
{
   return &m_PrecasterDesignGirderData;
}

const CTxDOTOptionalDesignGirderData* CTxDOTOptionalDesignData::GetPrecasterDesignGirderData() const
{
   return &m_PrecasterDesignGirderData;
}

// Let our observers listen
void CTxDOTOptionalDesignData::Attach(ITxDataObserver* pObserver)
{
   ASSERT(pObserver!=nullptr);
   m_pObservers.insert(pObserver);
}

void CTxDOTOptionalDesignData::Detach(ITxDataObserver* pObserver)
{
   m_pObservers.erase(pObserver);
}

void CTxDOTOptionalDesignData::FireChanged(ITxDataObserver::ChangeType change)
{
   // notify our observers we changed
   for(std::set<ITxDataObserver*>::iterator it=m_pObservers.begin(); it!=m_pObservers.end(); it++)
   {
      ITxDataObserver* pit = *it;
      pit->OnTxDotDataChanged(change);
   }
}
