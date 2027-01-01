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
#include "TxDOTOptionalDesignGirderData.h"

class CTxDOTOptionalDesignData;
class pgsGirderArtifact;

/*****************************************************************************
INTERFACE
   IGetTogaData

   Interface to work through broker to get TOGA project data

DESCRIPTION
   Interface to work through broker to get TOGA project data
*****************************************************************************/
// {9454556F-E6F9-4c1c-BE34-6BF9027003D6}
DEFINE_GUID(IID_IGetTogaData, 
0x9454556f, 0xe6f9, 0x4c1c, 0xbe, 0x34, 0x6b, 0xf9, 0x2, 0x70, 0x3, 0xd6);
class __declspec(uuid("{9454556F-E6F9-4c1c-BE34-6BF9027003D6}")) IGetTogaData
{
public:
   virtual const CTxDOTOptionalDesignData* GetTogaData() = 0;
};


/*****************************************************************************
INTERFACE
   IGetTogaResults

   Interface to work through broker to get TOGA analysis results

DESCRIPTION
   Interface to work through broker to get TOGA analysis results
*****************************************************************************/
// {0D8A01DE-304F-48df-9650-EA797D059BF4}
DEFINE_GUID(IID_IGetTogaResults, 
0xd8a01de, 0x304f, 0x48df, 0x96, 0x50, 0xea, 0x79, 0x7d, 0x5, 0x9b, 0xf4);
class __declspec(uuid("{0D8A01DE-304F-48df-9650-EA797D059BF4}")) IGetTogaResults
{
public:
   // Values from "original design" configuration
   virtual void GetControllingTensileStress(Float64* pStress, Float64* pStressFactor, Float64* pDistFromStart) = 0;
   virtual void GetControllingCompressiveStress(Float64* pStress, Float64* pStressFactor, Float64* pDistFromStart) = 0;

   virtual Float64 GetRequiredUltimateMoment() = 0;
   virtual Float64 GetUltimateMomentCapacity() = 0;

   virtual Float64 GetMaximumCamber() = 0;

   virtual Float64 GetRequiredFc() = 0;
   virtual Float64 GetRequiredFci() = 0;

   // Values from fabricator optional design
   virtual const pgsGirderArtifact* GetFabricatorDesignArtifact() = 0;
   virtual Float64 GetFabricatorMaximumCamber() = 0;

   virtual bool ShearPassed() = 0;
};


/*****************************************************************************
CLASS 
   CTxDOTOptionalDesignData

  Class to manage input data for TxDOT Optional Girder Analysis plugin

DESCRIPTION
   Utility class for TxDOT Optional Girder Analysis description data. This class encapsulates all
   the input data and implements the IStructuredLoad and IStructuredSave persistence interfaces.

LOG
   rdp : 02.19.2010 : Created file
*****************************************************************************/

class CTxDOTOptionalDesignData
{
   friend CTxDOTOptionalDesignGirderData;
public:
   CTxDOTOptionalDesignData();
   ~CTxDOTOptionalDesignData();

   // Data
   // First, Template Data
   void SetGirderEntryName(const CString& value);
   CString GetGirderEntryName();

   void SetLeftConnectionEntryName(const CString& value);
   CString GetLeftConnectionEntryName();

   void SetRightConnectionEntryName(const CString& value);
   CString GetRightConnectionEntryName();

   void SetPGSuperFileName(const CString& value);
   CString GetPGSuperFileName();

   void SetGirderConcreteUnitWeight(Float64 uw);
   Float64 GetGirderConcreteUnitWeight();

   // Bridge Input Data
   void SetBridge(const CString& text);
   CString GetBridge() const;

   void SetBridgeID(const CString& text);
   CString GetBridgeID() const;

   void SetJobNumber(const CString& text);
   CString GetJobNumber() const;

   void SetEngineer(const CString& text);
   CString GetEngineer() const;

   void SetCompany(const CString& text);
   CString GetCompany() const;

   void SetComments(const CString& text);
   CString GetComments() const;

   void SetSpanNo(const CString& val);
   CString GetSpanNo() const;

   void SetBeamNo(const CString& val);
   CString GetBeamNo() const;

   // TRICKY: Beam type is also file name of .togt template file
   void SetBeamType(const CString& text, bool doFire=true);
   CString GetBeamType() const;

   void SetBeamSpacing(Float64 val);
   Float64 GetBeamSpacing() const;

   void SetSpanLength(Float64 val);
   Float64 GetSpanLength() const;

   void SetSlabThickness(Float64 val);
   Float64 GetSlabThickness() const;

   void SetRelativeHumidity(Float64 val);
   Float64 GetRelativeHumidity() const;

   void SetLldfMoment(Float64 val);
   Float64 GetLldfMoment() const;

   void SetLldfShear(Float64 val);
   Float64 GetLldfShear() const;

   void SetEcSlab(Float64 val);
   Float64 GetEcSlab() const;

   void SetEcBeam(Float64 val);
   Float64 GetEcBeam() const;

   void SetFcSlab(Float64 val);
   Float64 GetFcSlab() const;

   void SetFt(Float64 val);
   Float64 GetFt() const;

   void SetFb(Float64 val);
   Float64 GetFb() const;

   void SetMu(Float64 val);
   Float64 GetMu() const;

   void SetWNonCompDc(Float64 val);
   Float64 GetWNonCompDc() const;

   void SetWCompDc(Float64 val);
   Float64 GetWCompDc() const;

   void SetWCompDw(Float64 val);
   Float64 GetWCompDw() const;

   void SetSelectedProjectCriteriaLibrary(const CString& rName);
   CString GetSelectedProjectCriteriaLibrary() const;

   // our girders
   CTxDOTOptionalDesignGirderData* GetOriginalDesignGirderData();
   const CTxDOTOptionalDesignGirderData* GetOriginalDesignGirderData() const;

   CTxDOTOptionalDesignGirderData* GetPrecasterDesignGirderData();
   const CTxDOTOptionalDesignGirderData* GetPrecasterDesignGirderData() const;

   // Let our observers listen
   void Attach(ITxDataObserver* pObserver);
   void Detach(ITxDataObserver* pObserver);

   // Resets all the input to default values.
   void ResetData();

   // Resets all number of strand input to zero
   void ResetStrandNoData();

	void Load(WBFL::System::IStructuredLoad* pStrLoad,std::shared_ptr<IEAFProgress> pProgress);
	void Save(WBFL::System::IStructuredSave* pStrSave,std::shared_ptr<IEAFProgress> pProgress);

private:
   CString m_GirderEntryName;
   CString m_LeftConnectionEntryName;
   CString m_RightConnectionEntryName;
   CString m_PGSuperFileName;
   Float64 m_GirderConcreteUnitWeight;

   CString m_Bridge;
   CString m_BridgeID;
   CString m_JobNumber;
   CString m_Engineer;
   CString m_Company;
   CString m_Comments;

   CString m_SpanNo;
   CString m_BeamNo;
   CString m_BeamType;
   Float64 m_BeamSpacing;
   Float64 m_SpanLength;
   Float64 m_SlabThickness;
   Float64 m_RelativeHumidity;
   Float64 m_LldfMoment;
   Float64 m_LldfShear;

   Float64 m_EcSlab;
   Float64 m_EcBeam;
   Float64 m_FcSlab;

   Float64 m_Ft;
   Float64 m_Fb;
   Float64 m_Mu;

   Float64 m_WNonCompDc;
   Float64 m_WCompDc;
   Float64 m_WCompDw;

   CString m_SelectedProjectCriteriaLibrary;

   // Girder data
   CTxDOTOptionalDesignGirderData m_OriginalDesignGirderData;
   CTxDOTOptionalDesignGirderData m_PrecasterDesignGirderData;

   // our observers
   std::set<ITxDataObserver*> m_pObservers;

   void FireChanged(ITxDataObserver::ChangeType change);

};
