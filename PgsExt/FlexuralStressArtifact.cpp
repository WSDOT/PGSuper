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

#include <PgsExt\PgsExtLib.h>
#include <PgsExt\FlexuralStressArtifact.h>
#include <PgsExt\CapacityToDemand.h>
#include <MathEx.h>

pgsFlexuralStressArtifact::pgsFlexuralStressArtifact()
{
   for ( int i = 0; i < 4; i++ )
   {
      pgsTypes::StressLocation stressLocation = (pgsTypes::StressLocation)i;
      m_bIsApplicable[stressLocation] = false;
      m_fPretension[stressLocation]   = 0.0;
      m_fPosttension[stressLocation]  = 0.0;
      m_fExternal[stressLocation]     = 0.0;
      m_fDemand[stressLocation]       = 0.0;
      m_fLimit[stressLocation]    = 0.0;
      m_bIsInPTZ[stressLocation]      = false;

      m_fAltAllowableStress[i]           = 0.0;
      m_bIsAltTensileStressApplicable[i] = false;

      m_AltTensileStressRequirements[i].Yna = 0.0;
      m_AltTensileStressRequirements[i].NAslope = 0.0;
      m_AltTensileStressRequirements[i].AreaTension = 0.0;
      m_AltTensileStressRequirements[i].T = 0.0;
      m_AltTensileStressRequirements[i].AsProvided = 0.0;
      m_AltTensileStressRequirements[i].AsRequired = 0.0;
      m_AltTensileStressRequirements[i].bIsAdequateRebar = true;
      m_bBiaxialStresses[i] = false;
      m_StressPointIdx[i] = INVALID_INDEX;

      m_FcReqd[pgsTypes::Compression][i] = NO_AVAILABLE_CONCRETE_STRENGTH;
      m_FcReqd[pgsTypes::Tension][i] = NO_AVAILABLE_CONCRETE_STRENGTH;
   }
}

pgsFlexuralStressArtifact::pgsFlexuralStressArtifact(const pgsPointOfInterest& poi, const StressCheckTask& task):
m_Poi(poi),m_Task(task)
{
   for ( int i = 0; i < 4; i++ )
   {
      pgsTypes::StressLocation stressLocation = (pgsTypes::StressLocation)i;
      m_bIsApplicable[stressLocation] = false;
      m_fPretension[stressLocation]   = 0.0;
      m_fPosttension[stressLocation]  = 0.0;
      m_fExternal[stressLocation]     = 0.0;
      m_fDemand[stressLocation]       = 0.0;
      m_fLimit[stressLocation]    = 0.0;
      m_bIsInPTZ[stressLocation]      = false;

      m_fAltAllowableStress[i]           = 0.0;
      m_bIsAltTensileStressApplicable[i] = false;

      m_AltTensileStressRequirements[i].Yna = 0.0;
      m_AltTensileStressRequirements[i].NAslope = 0.0;
      m_AltTensileStressRequirements[i].AreaTension = 0.0;
      m_AltTensileStressRequirements[i].T = 0.0;
      m_AltTensileStressRequirements[i].AsProvided = 0.0;
      m_AltTensileStressRequirements[i].AsRequired = 0.0;
      m_AltTensileStressRequirements[i].bIsAdequateRebar = true;
      m_bBiaxialStresses[i] = false;
      m_StressPointIdx[i] = INVALID_INDEX;

      m_FcReqd[pgsTypes::Compression][i] = NO_AVAILABLE_CONCRETE_STRENGTH;
      m_FcReqd[pgsTypes::Tension][i] = NO_AVAILABLE_CONCRETE_STRENGTH;
   }
}

void pgsFlexuralStressArtifact::SetPointOfInterest(const pgsPointOfInterest& poi)
{
   m_Poi = poi;
}

const pgsPointOfInterest& pgsFlexuralStressArtifact::GetPointOfInterest() const
{
   return m_Poi;
}

void pgsFlexuralStressArtifact::SetTask(const StressCheckTask& task)
{
   m_Task = task;
}

const StressCheckTask& pgsFlexuralStressArtifact::GetTask() const
{
   return m_Task;
}

bool pgsFlexuralStressArtifact::operator<(const pgsFlexuralStressArtifact& rOther) const
{
   return m_Poi < rOther.m_Poi;
}

void pgsFlexuralStressArtifact::IsApplicable(pgsTypes::StressLocation stressLocation,bool bIsApplicable)
{
   m_bIsApplicable[stressLocation] = bIsApplicable;
}

bool pgsFlexuralStressArtifact::IsApplicable(pgsTypes::StressLocation stressLocation) const
{
   return m_bIsApplicable[stressLocation];
}

void pgsFlexuralStressArtifact::SetPretensionEffects(pgsTypes::StressLocation stressLocation,Float64 fPS)
{
   m_fPretension[stressLocation] = fPS;
}

Float64 pgsFlexuralStressArtifact::GetPretensionEffects(pgsTypes::StressLocation stressLocation) const
{
   return m_fPretension[stressLocation];
}

void pgsFlexuralStressArtifact::SetPosttensionEffects(pgsTypes::StressLocation stressLocation,Float64 fPT)
{
   m_fPosttension[stressLocation] = fPT;
}

Float64 pgsFlexuralStressArtifact::GetPosttensionEffects(pgsTypes::StressLocation stressLocation) const
{
   return m_fPosttension[stressLocation];
}

void pgsFlexuralStressArtifact::SetExternalEffects(pgsTypes::StressLocation stressLocation,Float64 f)
{
   m_fExternal[stressLocation] = f;
}

Float64 pgsFlexuralStressArtifact::GetExternalEffects(pgsTypes::StressLocation stressLocation) const
{
   return m_fExternal[stressLocation];
}

void pgsFlexuralStressArtifact::SetDemand(pgsTypes::StressLocation stressLocation,Float64 fDemand)
{
   m_fDemand[stressLocation] = fDemand;
}

Float64 pgsFlexuralStressArtifact::GetDemand(pgsTypes::StressLocation stressLocation) const
{
   return m_fDemand[stressLocation];
}

void pgsFlexuralStressArtifact::SetStressPointIndex(pgsTypes::StressLocation stressLocation,IndexType stressPointIdx)
{
   m_StressPointIdx[stressLocation] = stressPointIdx;
}

IndexType pgsFlexuralStressArtifact::GetStressPointIndex(pgsTypes::StressLocation stressLocation) const
{
   return m_StressPointIdx[stressLocation];
}

void pgsFlexuralStressArtifact::IsInPrecompressedTensileZone(pgsTypes::StressLocation stressLocation,bool bIsInPTZ)
{
   m_bIsInPTZ[stressLocation] = bIsInPTZ;
}

bool pgsFlexuralStressArtifact::IsInPrecompressedTensileZone(pgsTypes::StressLocation stressLocation) const
{
   return m_bIsInPTZ[stressLocation];
}

void pgsFlexuralStressArtifact::SetCapacity(pgsTypes::StressLocation stressLocation,Float64 fLimit)
{
   m_fLimit[stressLocation] = fLimit;
}

Float64 pgsFlexuralStressArtifact::GetCapacity(pgsTypes::StressLocation stressLocation) const
{
   return m_fLimit[stressLocation];
}


void pgsFlexuralStressArtifact::SetRequiredConcreteStrength(pgsTypes::StressType stressType, pgsTypes::StressLocation stressLocation,Float64 fcReqd)
{
   m_FcReqd[stressType][stressLocation] = fcReqd;
}

Float64 pgsFlexuralStressArtifact::GetRequiredConcreteStrength(pgsTypes::StressType stressType, pgsTypes::StressLocation stressLocation) const
{
   return m_FcReqd[stressType][stressLocation];
}

Float64 pgsFlexuralStressArtifact::GetRequiredConcreteStrength(pgsTypes::StressLocation topLocation, pgsTypes::StressLocation bottomLocation) const
{
   // Only the strengths for the stress type of this check, at the locations where it applies, were calculated. The others still have the initial value, which is
   // also NO_AVAILABLE_CONCRETE_STRENGTH. That's why they must be skipped, and why the greatest of all values can't be used: it hides that there isn't a strength that works.
   Float64 fcReqd = 0;
   for (auto stressLocation : { topLocation, bottomLocation })
   {
      if (!m_bIsApplicable[stressLocation])
      {
         continue;
      }

      Float64 fc = m_FcReqd[m_Task.stressType][stressLocation];
      if (fc < 0)
      {
         return fc;
      }
      fcReqd = Max(fcReqd, fc);
   }
   return fcReqd;
}

Float64 pgsFlexuralStressArtifact::GetRequiredBeamConcreteStrength() const
{
   return GetRequiredConcreteStrength(pgsTypes::TopGirder, pgsTypes::BottomGirder);
}

Float64 pgsFlexuralStressArtifact::GetRequiredDeckConcreteStrength() const
{
   return GetRequiredConcreteStrength(pgsTypes::TopDeck, pgsTypes::BottomDeck);
}

void pgsFlexuralStressArtifact::SetAlternativeTensileStressRequirements(pgsTypes::StressLocation stressLocation, const WBFL::GenericBridgeTools::AlternativeTensileStressRequirements& requirements,Float64 fHigherAllowable,bool bBiaxialStresses)
{
   m_AltTensileStressRequirements[stressLocation] = requirements;
   m_fAltAllowableStress[stressLocation] = fHigherAllowable;
   m_bIsAltTensileStressApplicable[stressLocation] = true;
   m_bBiaxialStresses[stressLocation] = bBiaxialStresses;
}

const WBFL::GenericBridgeTools::AlternativeTensileStressRequirements& pgsFlexuralStressArtifact::GetAlternativeTensileStressRequirements(pgsTypes::StressLocation stressLocation) const
{
   return m_AltTensileStressRequirements[stressLocation];
}

bool pgsFlexuralStressArtifact::BiaxialStresses(pgsTypes::StressLocation stressLocation) const
{
   return m_bBiaxialStresses[stressLocation];
}

Float64 pgsFlexuralStressArtifact::GetAlternativeAllowableTensileStress(pgsTypes::StressLocation stressLocation) const
{
   return m_fAltAllowableStress[stressLocation];
}

bool pgsFlexuralStressArtifact::IsWithRebarAllowableStressApplicable(pgsTypes::StressLocation stressLocation) const
{
   return m_bIsAltTensileStressApplicable[stressLocation];
}

bool pgsFlexuralStressArtifact::WasWithRebarAllowableStressUsed(pgsTypes::StressLocation stressLocation) const
{
   // If 0.0 < na, then section was in compression (0 is at top of section with positive going up - girder section coordinates)
   bool bWasUsed = (m_AltTensileStressRequirements[stressLocation].Yna < 0.0) && (m_AltTensileStressRequirements[stressLocation].AsRequired <= m_AltTensileStressRequirements[stressLocation].AsProvided) ? true : false;
#if defined _DEBUG
   if ( bWasUsed )
   {
      ATLASSERT(m_bIsAltTensileStressApplicable[stressLocation]);
   }
#endif
   return bWasUsed;
}

bool pgsFlexuralStressArtifact::Passed(pgsTypes::StressLocation stressLocation) const
{
   return StressedPassed(stressLocation);
}

bool pgsFlexuralStressArtifact::StressedPassed(pgsTypes::StressLocation stressLocation) const
{
   Float64 fStress = GetDemand(stressLocation);
   if ( m_Task.stressType == pgsTypes::Compression )
   {
      if ( IsTopStressLocation(stressLocation) && m_bIsApplicable[stressLocation] )
      {
         if ( (fStress < m_fLimit[stressLocation] && !IsEqual(m_fLimit[stressLocation],fStress,0.001)) )
         {
            return false;
         }
      }

      if ( IsBottomStressLocation(stressLocation) && m_bIsApplicable[stressLocation] )
      {
         if ( (fStress < m_fLimit[stressLocation] && !IsEqual(m_fLimit[stressLocation],fStress,0.001)) )
         {
            return false;
         }
      }

      // If top and bottom passed or if top and bottom are not applicable
      return true;
   }
   else
   {
      if (m_AltTensileStressRequirements[stressLocation].AsRequired <= m_AltTensileStressRequirements[stressLocation].AsProvided && !IsZero(m_AltTensileStressRequirements[stressLocation].AsProvided) )
      {
        // If we have adequate rebar, we can use higher limit
         return TensionPassedWithRebar(fStress,stressLocation); 
      }
      else
      {
         return TensionPassedWithoutRebar(fStress,stressLocation);
      }
   }

   ATLASSERT(false); // should never get here
   return false;
}

bool pgsFlexuralStressArtifact::TensionPassedWithRebar(Float64 fTens,pgsTypes::StressLocation stressLocation) const
{
   if ( m_bIsApplicable[stressLocation] )
   {
      if ( (m_fAltAllowableStress[stressLocation] < fTens && !IsEqual(m_fAltAllowableStress[stressLocation],fTens,0.001) ) )
      {
         return false;
      }
   }

   return true;
}

bool pgsFlexuralStressArtifact::TensionPassedWithoutRebar(Float64 fTens,pgsTypes::StressLocation stressLocation) const
{
   if ( m_bIsApplicable[stressLocation] )
   {
      if ( ( m_fLimit[stressLocation] < fTens && !IsEqual(m_fLimit[stressLocation],fTens,0.001)) )
      {
         return false;
      }
   }

   return true;
}

bool pgsFlexuralStressArtifact::BeamPassed() const
{
   if ( !Passed(pgsTypes::TopGirder) )
   {
      return false;
   }

   if ( !Passed(pgsTypes::BottomGirder) )
   {
      return false;
   }

   return true;
}

bool pgsFlexuralStressArtifact::DeckPassed() const
{
   if ( !Passed(pgsTypes::TopDeck) )
   {
      return false;
   }

   if ( !Passed(pgsTypes::BottomDeck) )
   {
      return false;
   }

   return true;
}

Float64 pgsFlexuralStressArtifact::GetBeamCDRatio() const
{
   return GetCDRatio(pgsTypes::TopGirder,pgsTypes::BottomGirder);
}

Float64 pgsFlexuralStressArtifact::GetDeckCDRatio() const
{
   return GetCDRatio(pgsTypes::TopDeck,pgsTypes::BottomDeck);
}

Float64 pgsFlexuralStressArtifact::GetCDRatio(pgsTypes::StressLocation topStressLocation,pgsTypes::StressLocation botStressLocation) const
{
   Float64 cdr_top = GetCDRatio(topStressLocation);
   Float64 cdr_bot = GetCDRatio(botStressLocation);

   Float64 cdr;

   if ( cdr_top < 0 && cdr_bot < 0)
   {
      // top and bottom are both N/A or SKIP
      // Figure out which to return
      if ( cdr_top == cdr_bot )
      {
         return cdr_top;
      }

      if ( m_bIsApplicable[topStressLocation] && !m_bIsApplicable[botStressLocation] )
      {
         return cdr_top;
      }
      else if ( !m_bIsApplicable[topStressLocation] && m_bIsApplicable[botStressLocation] )
      {
         return cdr_bot;
      }
      else
      {
         return Min(cdr_top,cdr_bot);
      }
   }
   else if ( 0 <= cdr_top && cdr_bot < 0 )
   {
      // Top only
      cdr = cdr_top;
   }
   else if ( cdr_top < 0 && 0 <= cdr_bot )
   {
      // Bottom only
      cdr = cdr_bot;
   }
   else
   {
      // controlling of top and bottom
      cdr = Min(cdr_top,cdr_bot);
   }

   // deal with case where round-off gives a CD Ratio of 1.0
   // but the spec check doesn't actually pass
   if ( IsEqual(cdr,1.0) && !(Passed(topStressLocation) && Passed(botStressLocation)) )
   {
      cdr = 0.99;
   }

   return cdr;
}

Float64 pgsFlexuralStressArtifact::GetCDRatio(Float64 c,Float64 d) const
{
   // skip the C/D ratio if capacity or demand is non-zero
   // cases of zero capacity and/or demand are dealt with below
   if ( !IsZero(d) && ::BinarySign(c) != ::BinarySign(d) )
   {
      return CDR_SKIP; // skip CD Ratio if signs aren't the same
   }

   if ( IsZero(d) )
   {
      // c/d -> don't want to divide by zero
      if ( IsZero(c) )
      {
         // 0/0, use a C/D of 1.0
         return 1.0;
      }
      else
      {
         // c/0 -> use infinity
         return CDR_INF;
      }
   }

   Float64 cdr = c/d;
   cdr = IsZero(cdr) ? 0 : cdr;

   // if the actual CD Ratio exceeds the constant that identifies
   // infinity, tweek the value so that 10+ is reported
   if ( CDR_INF <= cdr )
   {
      cdr = CDR_LARGE;
   }

   return cdr;
}

Float64 pgsFlexuralStressArtifact::GetCDRatio(pgsTypes::StressLocation stressLocation) const
{
   if ( !m_bIsApplicable[stressLocation] )
   {
      return CDR_NA;
   }

   Float64 d = m_fDemand[stressLocation];
   Float64 c;
   if ( WasWithRebarAllowableStressUsed(stressLocation) )
   {
      c = m_fAltAllowableStress[stressLocation];
   }
   else
   {
      c = m_fLimit[stressLocation];
   }

   return GetCDRatio(c,d);
}
