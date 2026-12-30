///////////////////////////////////////////////////////////////////////
// PGSuper - Prestressed Girder SUPERstructure Design and Analysis
// Copyright (C) 1999-2026  Washington State Department of Transportation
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

// Tests for the configuration servers in the registry (PgsExt\CatalogServers.h). Several instances of the
// programs, and earlier versions of them, share these settings. They can be read and written at the same time.

#include <PgsExt\PgsExtLib.h>
#include <PgsExt\CatalogServers.h>
#include "CppUnitTest.h"

#include <System/ExpectThrow.h>
#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <memory>
#include <thread>

using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace
{
   // Keeps its settings in a registry key that is only used for these tests
   class TestApp : public CWinApp
   {
   public:
      TestApp() : CWinApp(_T("CatalogServers")) {}

      BOOL InitInstance() override
      {
         m_RegistryKeyName.Format(_T("PGSuperUnitTests_%lu"), ::GetCurrentProcessId());
         SetRegistryKey(m_RegistryKeyName);
         return CWinApp::InitInstance();
      }

      void DeleteSettings()
      {
         ::RegDeleteTree(HKEY_CURRENT_USER, _T("Software\\") + m_RegistryKeyName);
      }

      // Deletes the servers the way earlier versions of the programs do before they save them
      void DeleteServers()
      {
         if (HKEY hAppKey = GetAppRegistryKey())
         {
            ::RegDeleteTree(hAppKey, _T("CatalogServers"));
            ::RegCloseKey(hAppKey);
         }
      }

   private:
      CString m_RegistryKeyName;
   } theApp;

   CCatalogServers LoadServers()
   {
      CCatalogServers servers;
      servers.SetAppName(_T("PGSuper"));
      servers.SetTemplateFileExtenstion(_T("pgt"));
      servers.LoadFromRegistry(&theApp);
      return servers;
   }

   void AddServer(CCatalogServers& servers, LPCTSTR strName)
   {
      servers.AddServer(new CHttpCatalogServer(_T("PGSuper"), CString(strName), CString(_T("http://www.example.com/")), _T("pgt")));
   }
}

namespace PGSuperUnitTests
{
   TEST_CLASS(CatalogServersTests)
   {
   public:
      TEST_METHOD_INITIALIZE(Initialize) { theApp.DeleteSettings(); }
      TEST_METHOD_CLEANUP(Cleanup) { theApp.DeleteSettings(); }

      TEST_METHOD(DefaultServers)
      {
         auto servers = LoadServers();
         Assert::AreEqual((IndexType)2, servers.GetServerCount());
         Assert::IsTrue(servers.IsServerDefined(_T("WSDOT")));
         Assert::IsTrue(servers.IsServerDefined(_T("TxDOT")));
      }

      TEST_METHOD(SaveAndLoad)
      {
         auto servers = LoadServers();
         AddServer(servers, _T("Mine"));
         AddServer(servers, _T("Other"));
         servers.SaveToRegistry(&theApp);

         auto loaded = LoadServers();
         Assert::AreEqual((IndexType)4, loaded.GetServerCount());
         Assert::IsTrue(loaded.IsServerDefined(_T("Mine")));
         Assert::IsTrue(loaded.IsServerDefined(_T("Other")));
      }

      TEST_METHOD(Save_KeepsServersFromOtherInstances)
      {
         auto first = LoadServers();
         auto second = LoadServers();
         AddServer(second, _T("Second"));
         second.SaveToRegistry(&theApp);

         // the first instance doesn't know about the server
         AddServer(first, _T("First"));
         first.SaveToRegistry(&theApp);

         auto loaded = LoadServers();
         Assert::IsTrue(loaded.IsServerDefined(_T("First")));
         Assert::IsTrue(loaded.IsServerDefined(_T("Second")));
      }

      TEST_METHOD(Save_DeletesRemovedServers)
      {
         auto servers = LoadServers();
         AddServer(servers, _T("Mine"));
         AddServer(servers, _T("Other"));
         servers.SaveToRegistry(&theApp);

         // the user interface edits a copy
         CCatalogServers copy(servers);
         copy.RemoveServer(_T("Mine"));
         servers = copy;
         servers.SaveToRegistry(&theApp);

         auto loaded = LoadServers();
         Assert::IsFalse(loaded.IsServerDefined(_T("Mine")));
         Assert::IsTrue(loaded.IsServerDefined(_T("Other")));
      }

      TEST_METHOD(Save_RenameChangesOnlyCase)
      {
         // the names of registry values aren't case sensitive, but the names of the servers are
         auto servers = LoadServers();
         AddServer(servers, _T("Mine"));
         servers.SaveToRegistry(&theApp);

         servers.RemoveServer(_T("Mine"));
         AddServer(servers, _T("MINE"));
         servers.SaveToRegistry(&theApp);

         auto loaded = LoadServers();
         Assert::AreEqual((IndexType)3, loaded.GetServerCount());
         Assert::IsTrue(loaded.IsServerDefined(_T("MINE")));
         Assert::IsFalse(loaded.IsServerDefined(_T("Mine")));
      }

      TEST_METHOD(Save_KeepsSettingsThatCannotBeRead)
      {
         // it could be from a later version of the program
         LoadServers().SaveToRegistry(&theApp);
         theApp.WriteProfileString(_T("CatalogServers"), _T("Unreadable"), _T("?"));

         auto servers = LoadServers();
         Assert::IsFalse(servers.IsServerDefined(_T("Unreadable")));
         servers.SaveToRegistry(&theApp);
         Assert::AreEqual(_T("?"), (LPCTSTR)theApp.GetProfileString(_T("CatalogServers"), _T("Unreadable")));
      }

      TEST_METHOD(Load_WhileAnotherInstanceSaves)
      {
         auto servers = LoadServers();
         AddServer(servers, _T("Mine"));
         AddServer(servers, _T("Other"));
         servers.SaveToRegistry(&theApp);

         std::atomic<bool> bStop = false;
         std::thread saver([&servers, &bStop] { while (!bStop) servers.SaveToRegistry(&theApp); });

         int nIncomplete = 0;
         for (int i = 0; i < 500; i++)
         {
            auto loaded = LoadServers();
            if (!loaded.IsServerDefined(_T("Mine")) || !loaded.IsServerDefined(_T("Other"))) nIncomplete++;
         }
         bStop = true;
         saver.join();
         Assert::AreEqual(0, nIncomplete);
      }

      TEST_METHOD(Load_WhileServersAreDeleted)
      {
         // Reading the servers never ended if the registry key was deleted at the same time
         auto servers = LoadServers();
         AddServer(servers, _T("Mine"));
         servers.SaveToRegistry(&theApp);
         const CString strSettings = theApp.GetProfileString(_T("CatalogServers"), _T("Mine"));

         // shared with the threads because the loader doesn't end if this test fails
         struct State
         {
            std::atomic<bool> bStop = false;
            std::atomic<int> nLoads = 0;
         };
         auto state = std::make_shared<State>();

         std::thread writer([state, strSettings]
         {
            while (!state->bStop)
            {
               theApp.DeleteServers();
               for (int i = 0; i < 20; i++)
               {
                  CString strName;
                  strName.Format(_T("Server %d"), i);
                  theApp.WriteProfileString(_T("CatalogServers"), strName, strSettings);
               }
            }
         });

         std::thread loader([state]
         {
            while (!state->bStop)
            {
               LoadServers();
               state->nLoads++;
            }
         });

         // the loader must keep going
         bool bStuck = false;
         for (int i = 0, nLoads = 0; i < 3 && !bStuck; i++)
         {
            ::Sleep(1000);
            bStuck = (state->nLoads == nLoads);
            nLoads = state->nLoads;
         }

         state->bStop = true;
         writer.join();
         if (bStuck) loader.detach(); else loader.join();
         Assert::IsFalse(bStuck, L"Loading the servers didn't end");
      }

      // Library and templates in a folder: a server without a network
      TEST_METHOD(AServerThatFails_SaysWhy)
      {
         namespace fs = std::filesystem;
         const fs::path folder = fs::temp_directory_path() / (L"CatalogServer" + std::to_wstring(::GetCurrentProcessId()));
         fs::remove_all(folder);
         fs::create_directories(folder / L"templates");
         fs::create_directories(folder / L"cache");
         const fs::path library = folder / L"Library.lbr", cache = folder / L"cache";
         CFileSystemCatalogServer server(_T("PGSuper"), _T("Test"), library.c_str(), (folder / L"templates").c_str(), _T("pgt"));

         // the library isn't there
         const auto problem = server.FindServerProblem();
         Assert::IsTrue(problem.has_value());
         Assert::IsTrue(0 <= problem->Find(library.c_str()));
         Assert::IsTrue(server.IsNetworkError());
         try
         {
            server.PopulateCatalog(_T("Test"), nullptr, cache.c_str());
            Assert::Fail(L"the library can't be copied");
         }
         catch (const PGS::XCatalogServer& e)
         {
            Assert::IsTrue(PGS::XCatalogServer::Reason::DownloadingFile == e.GetReasonCode());
            Assert::IsTrue(std::wstring::npos != e.GetUserMessage().find(library.c_str()));
         }

         // now it is, with a template in a folder
         { std::ofstream file(library); file << "library"; }
         const fs::path templates = folder / L"templates" / L"WF";
         fs::create_directories(templates);
         { std::ofstream file(templates / L"WF74G.pgt"); file << "template"; }
         Assert::IsFalse(server.FindServerProblem().has_value());
         server.PopulateCatalog(_T("Test"), nullptr, cache.c_str());
         Assert::IsTrue(fs::exists(cache / L"MasterLibrary.lbr"));
         const auto countTemplates = [&] { return std::count_if(fs::recursive_directory_iterator(cache), fs::recursive_directory_iterator(), [](const auto& entry) { return entry.path().filename() == L"WF74G.pgt"; }); };
         Assert::AreEqual(ptrdiff_t(1), countTemplates());

         // a template that can't be read: another program has it open
         fs::remove_all(cache);
         fs::create_directories(cache);
         const HANDLE hFile = ::CreateFile((templates / L"WF74G.pgt").c_str(), GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
         Assert::IsTrue(hFile != INVALID_HANDLE_VALUE);
         const auto e = WBFL::System::ExpectThrow<PGS::XCatalogServer>([&] { server.PopulateCatalog(_T("Test"), nullptr, cache.c_str()); });
         ::CloseHandle(hFile);
         Assert::IsTrue(std::wstring::npos != e.GetUserMessage().find(L"WF74G.pgt"));
         fs::remove_all(folder);
      }
   };
}
