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

#include <psgLib/PGSExceptions.h>
#include <EAF/Boundary.h>
#include <System/Logger.h>
#include <format>
#include <string>

// How the program calls an importer or exporter. See devdocs "Error Handling", "Plug-ins and extension agents".
// No windows are needed, so the unit tests can use it.

namespace PGS
{
   /// Calls a plug-in for the user. Everything in the log until it returns has the name of the plug-in.
   ///
   /// Exceptions with a message for the user go on unchanged. Any other exception is an error in the plug-in. The user gets a message
   /// that names the plug-in, because the author may be somebody else than the author of the program. The program then offers to save
   /// and closes, as after an unexpected error of its own: the plug-in can have changed anything.
   template <class F>
   auto CallPlugin(const std::_tstring& name, F&& call)
   {
      WBFL::EAF::OperationScope operation(std::format(_T("Plug-in {}"), name));
      try
      {
         return call();
      }
      catch (const WBFL::EAF::XUnwind&)
      {
         throw;
      }
      catch (const WBFL::EAF::XShutDown&)
      {
         throw;
      }
#if defined(__AFX_H__)
      catch (CException*)
      {
         throw; // MFC shows its own message, and deletes the exception
      }
#endif
      catch (...) // conformance: it becomes the cause of the new exception, so the log has both
      {
         PGS_THROW_SHUTDOWN(General, std::format(_T("An internal error occurred in the plug-in \"{}\"."), name), { {_T("plug-in"), name} });
      }
   }

   /// Calls a plug-in while the program starts, when one that fails must not stop the others or the program.
   /// @return false if it failed. The reason is in the log.
   template <class F>
   bool TryPlugin(const std::_tstring& name, F&& call) noexcept
   {
      return !WBFL::EAF::Boundary::Run(_T("PGS.Plugins"), std::format(_T("Plug-in {}"), name), std::forward<F>(call)).has_value();
   }
}
