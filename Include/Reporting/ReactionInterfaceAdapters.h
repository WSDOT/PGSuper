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

#include <Reporting\ReportingExp.h>
#include <PGSuperTypes.h>
#include <IFace\Bridge.h>
#include <IFace\AnalysisResults.h>
#include <IFace\Intervals.h>
#include <IFace/PointOfInterest.h>


/*****************************************************************************
CLASS 
   ReactionLocation and IReactionLocationContainer

   Utility classes for defining reaction locations, iterating them, and reporting the location

DESCRIPTION
***************************************************************************/

// Enum that describes the type of reaction report to be generated
enum ReactionTableType { PierReactionsTable, BearingReactionsTable};

typedef std::vector<ReactionLocation> ReactionLocationContainer;
typedef std::vector<ReactionLocation>::const_iterator ReactionLocationIterator;

class REPORTINGCLASS ReactionLocationIter
{
public:
   ReactionLocationIter(const ReactionLocationContainer& container);

   void First();
   void Next();
   bool IsDone();
   const ReactionLocation& CurrentItem();

private:
   ReactionLocationIter();
   const ReactionLocationContainer& m_rContainer;
   ReactionLocationIterator m_Iter;
};


/****************************************************************************
CLASS
   IProductReactionAdapter
****************************************************************************/
// Use a local adapter so we can use either the IProductForces or IBearingDesign interfaces
// to provide results for the table.
// First the pure virtual adapter class:
class IProductReactionAdapter
{
public:
   virtual ~IProductReactionAdapter() {};
   virtual ReactionLocationIter GetReactionLocations(std::shared_ptr<IBridge> pBridge, std::shared_ptr<IPointOfInterest> pPoi) = 0;
   virtual bool DoReportAtPier(PierIndexType pier,const CGirderKey& girderKey)=0;

   virtual Float64 GetReaction(IntervalIndexType intervalIdx, const ReactionLocation& rLocation, pgsTypes::ProductForceType pfType, pgsTypes::BridgeAnalysisType bat) = 0;
   virtual void GetLiveLoadReaction(IntervalIndexType intervalIdx,pgsTypes::LiveLoadType llType, const ReactionLocation& rLocation,pgsTypes::BridgeAnalysisType bat,
                                    bool bIncludeImpact,bool bIncludeLLDF,Float64* pRmin,Float64* pRmax,
                                    VehicleIndexType* pMinConfig = nullptr,VehicleIndexType* pMaxConfig = nullptr) = 0;
};

/////////////////////////////////////////
// ProductForcesReactionAdapter
//
// Adapter class to return pier total reactions

class REPORTINGCLASS ProductForcesReactionAdapter: public IProductReactionAdapter
{
public:
   ProductForcesReactionAdapter(std::weak_ptr<IReactions> pReactions,const CGirderKey& girderKey);
   virtual ~ProductForcesReactionAdapter();

   ReactionLocationIter GetReactionLocations(std::shared_ptr<IBridge> pBridge, std::shared_ptr<IPointOfInterest> pPoi) override;
   bool DoReportAtPier(PierIndexType pier,const CGirderKey& girderKey) override;
   Float64 GetReaction(IntervalIndexType intervalIdx,const ReactionLocation& rLocation,pgsTypes::ProductForceType pfTy,pgsTypes::BridgeAnalysisType bat) override;
   void GetLiveLoadReaction(IntervalIndexType intervalIdx,pgsTypes::LiveLoadType llType, const ReactionLocation& rLocation,pgsTypes::BridgeAnalysisType bat,
                                    bool bIncludeImpact,bool bIncludeLLDF,Float64* pRmin,Float64* pRmax,
                                    VehicleIndexType* pMinConfig=nullptr, VehicleIndexType* pMaxConfig=nullptr) override;

private:
   std::weak_ptr<IReactions> m_pReactions;
   CGirderKey m_GirderKey;
   ReactionLocationContainer m_Locations;
};

///////////////////////////////////////////////
//   BearingDesignProductReactionAdapter
//
// Adapter to get bearing reactions. Note we have to play a game here because IProductForces wants reactions by pier
// and IBearingDesign returns them by span
class REPORTINGCLASS BearingDesignProductReactionAdapter: public IProductReactionAdapter
{
public:
   BearingDesignProductReactionAdapter(std::weak_ptr<IBearingDesign> pForces, IntervalIndexType intervalIdx, const CGirderKey& girderKey);
   virtual ~BearingDesignProductReactionAdapter();

   ReactionLocationIter GetReactionLocations(std::shared_ptr<IBridge> pBridge, std::shared_ptr<IPointOfInterest> pPoi) override;
   bool DoReportAtPier(PierIndexType pier,const CGirderKey& girderKey) override;
   Float64 GetReaction(IntervalIndexType intervalIdx,const ReactionLocation& rLocation,pgsTypes::ProductForceType pfTy,pgsTypes::BridgeAnalysisType bat) override;
   void GetLiveLoadReaction(IntervalIndexType intervalIdx,pgsTypes::LiveLoadType llType, const ReactionLocation& rLocation,pgsTypes::BridgeAnalysisType bat,
                                    bool bIncludeImpact,bool bIncludeLLDF,Float64* pRmin,Float64* pRmax,
                                    VehicleIndexType* pMinConfig=nullptr, VehicleIndexType* pMaxConfig=nullptr) override;
private:
   std::weak_ptr<IBearingDesign> m_pBearingDesign;
   CGirderKey m_GirderKey;
   ReactionLocationContainer m_Locations;
   IntervalIndexType m_IntervalIdx;
};

/*****************************************************************************
CLASS 
   ICmbLsReactionAdapter

   Utility adapter class for redirecting reaction interfaces so they can be used by the same 
   reporting clients

DESCRIPTION

LOG
*****************************************************************************/


class ICmbLsReactionAdapter
{
public:
   virtual ~ICmbLsReactionAdapter() {};
   virtual ReactionLocationIter GetReactionLocations(std::shared_ptr<IBridge> pBridge, std::shared_ptr<IPointOfInterest> pPoi) = 0;
   virtual bool DoReportAtPier(PierIndexType pier,const CGirderKey& girderKey)=0;

   // From ICombinedForces
   virtual Float64 GetReaction(IntervalIndexType intervalIdx,LoadingCombinationType combo,const ReactionLocation& rLocation,pgsTypes::BridgeAnalysisType bat,ResultsType type) = 0;
   virtual void GetCombinedLiveLoadReaction(IntervalIndexType intervalIdx,pgsTypes::LiveLoadType llType,const ReactionLocation& rLocation,pgsTypes::BridgeAnalysisType bat,bool bIncludeImpact,Float64* pRmin,Float64* pRmax) = 0;
};

class REPORTINGCLASS CombinedLsForcesReactionAdapter: public ICmbLsReactionAdapter
{
public:
   CombinedLsForcesReactionAdapter(std::weak_ptr<IReactions> pReactions, std::weak_ptr<ILimitStateForces> pForces, const CGirderKey& girderKey);
   virtual ~CombinedLsForcesReactionAdapter();

   ReactionLocationIter GetReactionLocations(std::shared_ptr<IBridge> pBridge, std::shared_ptr<IPointOfInterest> pPoi) override;
   bool DoReportAtPier(PierIndexType pier,const CGirderKey& girderKey) override;
   Float64 GetReaction(IntervalIndexType intervalIdx,LoadingCombinationType combo,const ReactionLocation& rLocation,pgsTypes::BridgeAnalysisType bat,ResultsType type) override;
   void GetCombinedLiveLoadReaction(IntervalIndexType intervalIdx,pgsTypes::LiveLoadType llType,const ReactionLocation& rLocation,pgsTypes::BridgeAnalysisType bat,bool bIncludeImpact,Float64* pRmin,Float64* pRmax) override;

private:
   std::weak_ptr<IReactions> m_pReactions;
   std::weak_ptr<ILimitStateForces> m_LsPointer;
   CGirderKey m_GirderKey;
   ReactionLocationContainer m_Locations;
};


// Adapter to get bearing reactions. Note we have to play a game here because IProductForces wants reactions by pier
// and IBearingDesign returns them by span
class REPORTINGCLASS CmbLsBearingDesignReactionAdapter: public ICmbLsReactionAdapter
{
public:
   CmbLsBearingDesignReactionAdapter(std::weak_ptr<IBearingDesign> pForces, IntervalIndexType intervalIdx, const CGirderKey& girderKey);
   virtual ~CmbLsBearingDesignReactionAdapter();

   ReactionLocationIter GetReactionLocations(std::shared_ptr<IBridge> pBridge, std::shared_ptr<IPointOfInterest> pPoi) override;
   bool DoReportAtPier(PierIndexType pier,const CGirderKey& girderKey) override;

   Float64 GetReaction(IntervalIndexType intervalIdx,LoadingCombinationType combo,const ReactionLocation& rLocation,pgsTypes::BridgeAnalysisType bat,ResultsType type) override;
   void GetCombinedLiveLoadReaction(IntervalIndexType intervalIdx,pgsTypes::LiveLoadType llType,const ReactionLocation& rLocation,pgsTypes::BridgeAnalysisType bat,bool bIncludeImpact,Float64* pRmin,Float64* pRmax) override;

   static ReactionLocationContainer GetBearingReactionLocations(IntervalIndexType intervalIdx, const CGirderKey& girderKey, std::shared_ptr<IBridge> pBridge, std::shared_ptr<IPointOfInterest> pPoi, std::shared_ptr<IBearingDesign> pBearing);

private:
   std::weak_ptr<IBearingDesign> m_pBearingDesign;
   CGirderKey m_GirderKey;
   ReactionLocationContainer m_Locations;
   IntervalIndexType m_IntervalIdx;
};


// Class that decides whether to print reaction data based on report type, boundary conditions,
// and interval
class ReactionDecider
{
public:
   ReactionDecider(ReactionTableType tableType, const ReactionLocation& location, const CGirderKey& girderKey,std::weak_ptr<IBridge> pBridge,std::weak_ptr<IIntervals> pIntervals);

   // If true, report results
   bool DoReport(IntervalIndexType intervalIdx);

private:
   bool              m_bAlwaysReport;
   IntervalIndexType m_ThresholdInterval;
};

/*****************************************************************************
CLASS 
   ReactionUnitValueTool

   Utility adapter class for outputting individual bearing reactions. This class
   reports the total reaction on the first line, and the total/numberings on the second line.
   If the table is a pier reaction table it only reports the total reaction.

DESCRIPTION

LOG
*****************************************************************************/

class ReactionUnitValueTool : public WBFL::Reporter::Composite
{
public:
   ReactionUnitValueTool(ReactionTableType tableType, WBFL::Reporter::ForceUnitValue reactUVal) :
   m_NumBearings(1),
   m_TableType(tableType),
   m_ReactUVal(reactUVal)
   {
   }

   void SetNumBearings(IndexType nb)
   {
      m_NumBearings = nb;
   }

   WBFL::Reporter::ReportContent& SetValue(Float64 val)
   {
      ClearContents();
      this->AddContent(m_ReactUVal.SetValue(val));

      if (m_TableType == BearingReactionsTable && m_NumBearings > 1 )
      {
         // add second line
         this->AddContent(WBFL::Reporter::LineBreakFactory::GetLineBreak());
         this->AddContent(m_ReactUVal.SetValue(val/m_NumBearings));
      }

      return *this;
   }


private:
   ReactionTableType m_TableType;
   WBFL::Reporter::ForceUnitValue m_ReactUVal;
   IndexType m_NumBearings; // if we are reporting bearings

   ReactionUnitValueTool();
};

