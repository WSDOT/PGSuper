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
#pragma once

#include <System/IStructuredLoad.h>
#include <System/IStructuredSave.h>
#include "PsgLibLib.h"

class CBridgeDescription2;
class CTimelineEvent;

/*****************************************************************************
CLASS 
   CErectPiersActivity

DESCRIPTION
   Encapsulates the data for the pier erection activity for permanent
   and temporary supports
*****************************************************************************/

class PSGLIBCLASS CSupportActivityBase
{
public:
   CSupportActivityBase();
   CSupportActivityBase(const CSupportActivityBase& rOther);
   ~CSupportActivityBase();

   CSupportActivityBase& operator= (const CSupportActivityBase& rOther);
   bool operator==(const CSupportActivityBase& rOther) const;
   bool operator!=(const CSupportActivityBase& rOther) const;

   void Enable(bool bEnable=true);
   bool IsEnabled() const;

   void Clear();

   void AddPier(PierIDType pierID);
   void AddPiers(const std::vector<PierIDType>& piers);
   const std::set<PierIDType>& GetPiers() const;
   bool HasPier(PierIDType pierID) const;
   void RemovePier(PierIDType pierID);
   IndexType GetPierCount() const;

   void AddTempSupport(SupportIDType tsID);
   void AddTempSupports(const std::vector<SupportIDType>& tempSupports);
   const std::set<SupportIDType>& GetTempSupports() const;
   bool HasTempSupport(SupportIDType tsID) const;
   void RemoveTempSupport(SupportIDType tsID);
   IndexType GetTemporarySupportCount() const;

   const std::vector<CClosureKey>& GetClosureKeys(const CBridgeDescription2* pBridgeDesc) const;

	void Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress);
	void Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress);

protected:
   void MakeCopy(const CSupportActivityBase& rOther);
   void MakeAssignment(const CSupportActivityBase& rOther);

   // called by load/save to give subclasses an opportunity to load/save data
   virtual void LoadSubclassData(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress);
   virtual void SaveSubclassData(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress);

   virtual LPCTSTR GetUnitName() = 0;
   virtual Float64 GetUnitVersion() = 0;

   virtual void ClearCaches();

   bool m_bEnabled;
   std::set<PierIDType> m_Piers;
   std::set<SupportIDType> m_TempSupports;

   mutable bool m_bUpdateClosureKeys;
   mutable std::vector<CClosureKey> m_vClosureKeys;

   friend CTimelineEvent;
};

class PSGLIBCLASS CErectPiersActivity : public CSupportActivityBase
{
protected:
   virtual LPCTSTR GetUnitName() { return _T("ErectPiers"); }
   virtual Float64 GetUnitVersion() { return 1.0; }
};

class PSGLIBCLASS CCastClosureJointActivity : public CSupportActivityBase
{
public:
   CCastClosureJointActivity();
   CCastClosureJointActivity(const CCastClosureJointActivity& rOther);

   CCastClosureJointActivity& operator= (const CCastClosureJointActivity& rOther);
   bool operator==(const CCastClosureJointActivity& rOther) const;
   bool operator!=(const CCastClosureJointActivity& rOther) const;

   Float64 GetTotalCuringDuration() const;
   void SetTotalCuringDuration(Float64 duration);

   void SetActiveCuringDuration(Float64 duration);
   Float64 GetActiveCuringDuration() const;

protected:
   virtual LPCTSTR GetUnitName() override { return _T("CastClosurePours"); }
   virtual Float64 GetUnitVersion() override { return 2.0; }

   void MakeCopy(const CCastClosureJointActivity& rOther);
   void MakeAssignment(const CCastClosureJointActivity& rOther);

   virtual void LoadSubclassData(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress) override;
   virtual void SaveSubclassData(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress) override;

   Float64 m_TotalCuringDuration; // total curing time (age of concrete when continuity between segments is acheived)
   Float64 m_ActiveCuringDuration; // duration of time closure is actively cured (used in shrinkage computations)
};
