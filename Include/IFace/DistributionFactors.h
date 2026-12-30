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

#include <WbflTypes.h>
#include <Details.h>
#include <PsgLib\Keys.h>
#include <LRFD\ILiveLoadDistributionFactor.h>
#include <vector>

namespace WBFL::Reporter { class Chapter; }
class IEAFDisplayUnits;

// Live load distribution factors of a girder in a span
struct LiveLoadDistributionFactors
{
   struct Factor
   {
      Float64 Controlling = 0;   // the factor that the program uses
      Float64 SingleLane = 0;    // one lane loaded, including the multiple presence factor
      Float64 MultipleLanes = 0; // two or more lanes loaded
      // All three are the same if the factors are input directly
   };

   Factor PositiveMoment;
   Factor NegativeMoment; // at the start of the span, on the ahead side of the pier
   Factor Shear;
};

/*****************************************************************************
INTERFACE
   ILiveLoadDistributionFactors

   Interface to get distribution factors

DESCRIPTION
   Interface to get distribution factors
*****************************************************************************/
// {61DC0CFA-7B2F-11d2-8854-006097C68A9C}
DEFINE_GUID(IID_ILiveLoadDistributionFactors, 
0x61dc0cfa, 0x7b2f, 0x11d2, 0x88, 0x54, 0x0, 0x60, 0x97, 0xc6, 0x8a, 0x9c);
class ILiveLoadDistributionFactors
{
public:
   // Verifies that certain curvature, stiffness, and parallelness requirements are satisfied. Must be called before computing LLDF. 
   // Returns bridge-wide range of applicability flag (LLDF_BWROA_*). Can be OR'd
   // If setting is RangeOfApplicabilityAction::Enforce, and ROA is out of range, an unwind exception is thrown.
   virtual Int32 VerifyDistributionFactorRequirements(const pgsPointOfInterest& poi) const = 0;

   // Test if ROA is exceeded. PGS::XUnwind (RefinedAnalysisRequired) is thrown if it is.
   virtual void TestRangeOfApplicability(const CSpanKey& spanKey) const = 0;

   virtual Float64 GetMomentDistFactor(const CSpanKey& spanKey,pgsTypes::LimitState ls,const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetNegMomentDistFactor(const CSpanKey& spanKey,pgsTypes::LimitState ls, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetNegMomentDistFactorAtPier(PierIndexType pierIdx,GirderIndexType gdrIdx,pgsTypes::LimitState ls,pgsTypes::PierFaceType pierFace, const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual Float64 GetShearDistFactor(const CSpanKey& spanKey,pgsTypes::LimitState ls, const GDRCONFIG* pConfig = nullptr) const = 0;

   virtual Float64 GetSkewCorrectionFactorForMoment(const CSpanKey& spanKey,pgsTypes::LimitState ls) const = 0;
   virtual Float64 GetSkewCorrectionFactorForShear(const CSpanKey& spanKey,pgsTypes::LimitState ls) const = 0;

   virtual void GetDistributionFactors(const pgsPointOfInterest& poi,pgsTypes::LimitState ls,Float64* pM,Float64* nM,Float64* V,const GDRCONFIG* pConfig = nullptr) const = 0;
   virtual void GetNegMomentDistFactorPoints(const CSpanKey& spanKey,Float64* dfPoints,IndexType* nPoints) const = 0;

   virtual void ReportDistributionFactors(const CGirderKey& girderKey,WBFL::Reporter::Chapter* pChapter,std::shared_ptr<IEAFDisplayUnits> pDisplayUnits) const = 0;
   virtual void ReportReactionDistributionFactors(const CGirderKey& girderKey, WBFL::Reporter::Chapter* pChapter, bool bSubHeading) const = 0;
   virtual void Run1250Tests(const CSpanKey& spanKey,pgsTypes::LimitState ls,LPCTSTR pid,LPCTSTR bridgeId,std::_tofstream& resultsFile, std::_tofstream& poiFile) const = 0;
   virtual Uint32 GetNumberOfDesignLanes(SpanIndexType spanIdx) const = 0;
   virtual Uint32 GetNumberOfDesignLanesEx(SpanIndexType spanIdx,Float64* pDistToSection,Float64* pCurbToCurb) const = 0;
   //---------------------------------------------------------------------
   // Get all types of factors
   virtual LiveLoadDistributionFactors GetDFResults(const CSpanKey& spanKey,pgsTypes::LimitState ls) const = 0;

   // returns mpf(#lanes/#beams)
   virtual Float64 GetDeflectionDistFactor(const CSpanKey& spanKey) const = 0;
   virtual Float64 GetDeflectionDistFactorEx(const CSpanKey& spanKey, Float64* pMPF, Uint32* pnLanes, GirderIndexType* pnGirders) const = 0;
};

/// Factors for strength and service limit states, and for fatigue
struct DistributionFactorPair
{
   Float64 Strength = 0;
   Float64 Fatigue = 0;
};

/// The factors of a girder in a span that a user can enter
struct SpanDistributionFactors
{
   CSpanKey Span;
   DistributionFactorPair PositiveMoment;
   DistributionFactorPair NegativeMoment;
   DistributionFactorPair Shear;
};

/// The factors of a girder at a pier that a user can enter
struct PierDistributionFactors
{
   PierIndexType Pier = INVALID_INDEX;
   GirderIndexType Girder = INVALID_INDEX;
   DistributionFactorPair NegativeMoment; // the larger of the factors on the back and ahead side of the pier
};

struct DistributionFactorTable
{
   std::vector<SpanDistributionFactors> Spans;
   std::vector<PierDistributionFactors> Piers;
};

/*****************************************************************************
INTERFACE
   IDistributionFactorInput

DESCRIPTION
   Changes how the live load distribution factors of the project are found, and calculates
   factors that can be entered. Windows, scripts and the resolutions in the Status Center use this.
*****************************************************************************/
// {3D0B6C52-8E0F-4B7C-9A43-5F1E27C8D6A1}
DEFINE_GUID(IID_IDistributionFactorInput,
0x3d0b6c52, 0x8e0f, 0x4b7c, 0x9a, 0x43, 0x5f, 0x1e, 0x27, 0xc8, 0xd6, 0xa1);
class IDistributionFactorInput
{
public:
   /// A row with zeros for every girder in every span and at every pier
   virtual DistributionFactorTable GetAllRows() const = 0;

   /// Calculates the factors of all girders with a method, without changing the project. The method can't be DirectlyInput.
   /// The factors are rounded to 0.0001, because they are for a user to see and change.
   /// Throws PGS::XUnwind if the factors can't be calculated with this method. It can't be used in an open edit.
   virtual DistributionFactorTable Calculate(pgsTypes::DistributionFactorMethod method, WBFL::LRFD::RangeOfApplicabilityAction action) const = 0;

   /// The same, only for the girders in rows. Rows for girders that don't exist are removed: spans can have different numbers of girders.
   virtual DistributionFactorTable Calculate(pgsTypes::DistributionFactorMethod method, WBFL::LRFD::RangeOfApplicabilityAction action, DistributionFactorTable rows) const = 0;

   /// Stores the factors and changes the method to DirectlyInput, as one edit. Factors of girders that aren't in the table stay.
   /// Throws PGS::XInput if a factor is negative or there isn't such a girder.
   virtual void Enter(const DistributionFactorTable& factors) = 0;

   /// Changes the method, and what to do outside the range of applicability, as one edit
   virtual void SetMethod(pgsTypes::DistributionFactorMethod method, WBFL::LRFD::RangeOfApplicabilityAction action) = 0;
};
