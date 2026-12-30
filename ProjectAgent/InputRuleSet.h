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

#include <System/ValidationReport.h>
#include <limits>

/// The number of the set of input rules that a file was saved with. It tells an old file from a file that was changed outside of the program.
///
/// Rules are added and changed between versions, so a file that was good can break one now. Such a file opens, with warnings. But the
/// program doesn't let anybody make input that breaks a rule, so it can't have saved a file that breaks one of the rules it had.
/// Somebody else wrote that, or the file is damaged, and it isn't opened.
///
/// A file without the number is from before there were rules. That is set 0.
///
/// When you add a rule, or make one stricter: increase Current and give the rule the new number in GetSetOfRule.
/// Nothing is needed when a rule is removed or allows more.
namespace PGS::InputRuleSet
{
   inline constexpr Uint32 None = 0;    // before there were rules
   inline constexpr Uint32 Current = 3; // 1: the first rules, 2: the curing time of the segments, 3: the project criteria

   // For a rule that a file can break without being changed. Example: project criteria for the latest edition get a new edition with a new
   // version of the program, and it doesn't have the shear method that was selected.
   inline constexpr Uint32 NotFromFile = (std::numeric_limits<Uint32>::max)();

   /// Returns the first set with this rule as strict as it is now
   Uint32 GetSetOfRule(const std::_tstring& rule);

   /// Returns the errors that a file saved with this set of rules can't have
   WBFL::System::ValidationReport GetErrorsNotFromProgram(const WBFL::System::ValidationReport& report, Uint32 fileRuleSet);
}
