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

#include <AgentTools.h>
#include <LRFD/LoadModifier.h>
#include <System/SectionValue.h>
#include <IFace/Project.h>
#include <PGSuperTypes.h>

namespace PGS
{
   /// Load modifiers (eta) of LRFD Eq. 3.4.1-1 for one limit state. They are 1.0 except for the strength limit states (LRFD 1.3.2.1).
   /// A load that adds to the extreme value has the maximum modifier (LRFD Eq. 1.3.2.1-2),
   /// a load that reduces it has the minimum modifier (LRFD Eq. 1.3.2.1-3). The LBAM load combinations use the same rule.
   class LoadModifiers
   {
   public:
      template <class Broker>
      LoadModifiers(const Broker& pBroker, pgsTypes::LimitState limitState)
      {
         if (!IsStrengthLimitState(limitState)) return;

         using Level = WBFL::LRFD::LoadModifier::Level;
         GET_IFACE2(pBroker, ILoadModifiers, pLoadModifiers);
         WBFL::LRFD::LoadModifier modifier;
         modifier.SetDuctilityFactor((Level)pLoadModifiers->GetDuctilityLevel(), pLoadModifiers->GetDuctilityFactor());
         modifier.SetImportanceFactor((Level)pLoadModifiers->GetImportanceLevel(), pLoadModifiers->GetImportanceFactor());
         modifier.SetRedundancyFactor((Level)pLoadModifiers->GetRedundancyLevel(), pLoadModifiers->GetRedundancyFactor());
         m_Min = modifier.GetLoadModifier(WBFL::LRFD::LimitState::StrengthI, WBFL::LRFD::Optimization::Min);
         m_Max = modifier.GetLoadModifier(WBFL::LRFD::LimitState::StrengthI, WBFL::LRFD::Optimization::Max);
      }

      /// Modifier of loads for which a minimum load factor is appropriate
      Float64 GetMin() const { return m_Min; }
      /// Modifier of loads for which a maximum load factor is appropriate. Live load always has this one.
      Float64 GetMax() const { return m_Max; }

      /// Load effect with its load factor and load modifier, for a minimum value.
      /// An effect that reduces the extreme value has the minimum load factor (LRFD 3.4.1).
      Float64 FactorForMin(Float64 effect, Float64 gMin, Float64 gMax) const { return effect * (effect <= 0 ? m_Max * gMax : m_Min * gMin); }
      /// Load effect with its load factor and load modifier, for a maximum value
      Float64 FactorForMax(Float64 effect, Float64 gMin, Float64 gMax) const { return effect * (0 <= effect ? m_Max * gMax : m_Min * gMin); }

      WBFL::System::SectionValue FactorForMin(const WBFL::System::SectionValue& effect, Float64 gMin, Float64 gMax) const
      {
         return { FactorForMin(effect.Left(), gMin, gMax), FactorForMin(effect.Right(), gMin, gMax) };
      }
      WBFL::System::SectionValue FactorForMax(const WBFL::System::SectionValue& effect, Float64 gMin, Float64 gMax) const
      {
         return { FactorForMax(effect.Left(), gMin, gMax), FactorForMax(effect.Right(), gMin, gMax) };
      }

   private:
      Float64 m_Min{ 1.0 };
      Float64 m_Max{ 1.0 };
   };
}
