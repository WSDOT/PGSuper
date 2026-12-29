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

// ProjectAgentImp.cpp : Implementation of CProjectAgentImp

#pragma once

/// @file The exceptions of PGSuper, PGSplice and TOGA. See devdocs "Error Handling".
///
/// They don't need MFC, so agents, scripts and programs without windows can use them.
/// They are here, in the lowest of PGSuper's libraries, because the library entries and the bridge description refuse input too.

#include "psgLibLib.h"
#include <EAF/EAFExceptions.h>

#pragma warning(push)
#pragma warning(disable:4251) // std members of exported classes; PGSuper and WBFL share the C++ run time DLL

namespace PGS
{
   /// Reasons for XInput
   enum class InputReason
   {
      InvalidValue,        ///< The value is wrong on its own, such as a negative span length
      UnknownLibraryEntry, ///< There isn't a library entry with this name
      BridgeCantBeBuilt,   ///< The edit is complete, but the bridge can't be built from the input, such as piers that are out of order
      FileNotFromProgram   ///< A file has input that the program never saves, so something else changed the file
   };

   /// A change to the input was refused. Nothing changed.
   class PSGLIBCLASS XInput : public WBFL::System::XBaseT<XInput, InputReason, WBFL::EAF::XUnwind>
   {
   public:
      using Reason = InputReason;
      using XBaseT::XBaseT;

      std::_tstring GetReasonText() const override;

      /// Refused input is normal, so it is a warning in the log
      WBFL::System::LogSeverity GetLogSeverity() const noexcept override;
   };

   /// Reasons for XUnwind. They replace the XREASON_ values
   enum class UnwindReason
   {
      ModelHasErrors,          ///< The input has errors, so nothing is calculated from it
      Unstable,                ///< The bridge isn't stable in one of its construction stages
      RefinedAnalysisRequired, ///< The approximate methods of the specification don't apply to this bridge
      OutsideSpecification,    ///< A value is outside the range of an equation in the specification
      SpecificationEdition,    ///< The method needs another edition of the specification
      ProjectCriteria,         ///< The project criteria doesn't have a setting the calculation needs
      AnalysisFailed,          ///< The structural analysis or an iteration didn't give an answer
      ImportFailed,            ///< Data from another program or file can't be used
      ExportFailed,            ///< The file, or the data for another program, can't be made
      Cancelled                ///< The user cancelled the request
   };

   /// A request can't be completed. Nothing changed, and the program carries on.
   class PSGLIBCLASS XUnwind : public WBFL::System::XBaseT<XUnwind, UnwindReason, WBFL::EAF::XUnwind>
   {
   public:
      using Reason = UnwindReason;
      using XBaseT::XBaseT;

      std::_tstring GetReasonText() const override;

      /// Error, but Info for a request that the user cancelled
      WBFL::System::LogSeverity GetLogSeverity() const noexcept override;
   };

   /// The program can't go on. EAF's reasons are enough for PGSuper
   using XShutDown = WBFL::EAF::XShutDown;

   /// Throws an exception with a message for the user. Use the PGS_THROW_ macros, which add the file and line.
   ///
   /// Inside a catch block, the caught exception becomes the cause, so the log has both.
   template <class X>
   [[noreturn]] void Throw(typename X::Reason reason, std::_tstring message, const std::_tstring& file, Uint32 line, WBFL::System::ContextFields context = {})
   {
      X x(reason, file, line, std::move(context), std::current_exception());
      x.SetUserMessage(std::move(message));
      throw x;
   }
}

#pragma warning(pop)

// The compiler's older preprocessor drops the comma before an empty __VA_ARGS__, the newer one needs __VA_OPT__ (as for WBFL_THROW)
#if defined(_MSVC_TRADITIONAL) && _MSVC_TRADITIONAL
#define PGS_THROW(ex, reason, message, ...) PGS::Throw<ex>(ex::Reason::reason, message, _T(__FILE__), __LINE__, __VA_ARGS__)
#else
#define PGS_THROW(ex, reason, message, ...) PGS::Throw<ex>(ex::Reason::reason, message, _T(__FILE__), __LINE__ __VA_OPT__(,) __VA_ARGS__)
#endif

/// Refuses a change to the input: PGS_THROW_INPUT(InvalidValue, message, {{_T("span"), spanIdx}, {_T("length"), length}});
/// The message is for the user. The name and value pairs are for the log and for scripts, and can be left out.
#define PGS_THROW_INPUT(reason, message, ...) PGS_THROW(PGS::XInput, reason, message, __VA_ARGS__)

/// Ends a request that can't be completed: PGS_THROW_UNWIND(ProjectCriteria, message);
#define PGS_THROW_UNWIND(reason, message, ...) PGS_THROW(PGS::XUnwind, reason, message, __VA_ARGS__)

/// Ends the program after offering to save: PGS_THROW_SHUTDOWN(ComponentCreationFailed, message);
/// A bridge with errors is never a reason for this.
#define PGS_THROW_SHUTDOWN(reason, message, ...) PGS_THROW(PGS::XShutDown, reason, message, __VA_ARGS__)
