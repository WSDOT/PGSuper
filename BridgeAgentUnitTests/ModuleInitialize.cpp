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

#include "stdafx.h"
#include "CppUnitTest.h"
#include <EAF/ComponentManager.h>
#include <initguid.h>
#include <Plugins/Beams.h>
#include <array>
#include <filesystem>

// Writes this test DLL's leak report, <DLL name>.leaks.txt, when the tests finish (Debug builds; see System/LeakReport.h)
#include <System/LeakReport.h>
WBFL_TEST_LEAK_REPORT();

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace BridgeAgentUnitTests
{
   // A library girder needs a beam type. The DLL is in the folder of the tests. It is registered with its full path, because there is no
   // EAF application that knows the folders.
   TEST_MODULE_INITIALIZE(LoadBeamTypes)
   {
      static const int address = 0;
      HMODULE module = nullptr;
      Assert::IsTrue(::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&address), &module));
      std::array<wchar_t, 1024> path{};
      ::GetModuleFileNameW(module, path.data(), static_cast<DWORD>(path.size()));
      const auto dll = std::filesystem::path(path.data()).replace_filename(L"PGSuperBeams.dll");
      // The name is the one in Application.Manifest.PGSuper: Visual Studio runs all test DLLs in one process, and PGSuper saves this name in files
      WBFL::EAF::ComponentManager::GetInstance().RegisterComponent(_T("Precast I-Beam"), CLSID_WFBeamFactory, dll.wstring());
   }

   TEST_MODULE_CLEANUP(UnloadBeamTypes)
   {
      WBFL::EAF::ComponentManager::Terminate();
   }
}
