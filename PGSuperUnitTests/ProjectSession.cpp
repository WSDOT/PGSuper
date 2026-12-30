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


#include "..\\WSDOTAgent\\StdAfx.h"
#include "CppUnitTest.h"
#include <initguid.h>
#include "ProjectSession.h"
#include <PGSuperCatCom.h>
#include <PGSpliceCatCom.h>
#include <EAF/Agent.h>
#include <EAF/ComponentLoader.h>
#include <EAF/ComponentManager.h>
#include <EAF/NotificationService.h>
#include <IFace/Artifact.h>
#include <IFace/Bridge.h>
#include <IFace/Constructability.h>
#include <IFace/DistributionFactors.h>
#include <IFace/DocumentType.h>
#include <IFace/GirderHandling.h>
#include <IFace/Intervals.h>
#include <IFace/PointOfInterest.h>
#include <IFace/PrestressForce.h>
#include <EAF/EAFUIIntegration.h>
#include <IFace/Project.h>
#include <IFace/RatingSpecification.h>
#include <PsgLib/BridgeDescription2.h>
#include <IFace/UpdateTemplates.h>
#include <IFace/VersionInfo.h>
#include <psgLib/BeamFamilyManager.h>
#include <psgLib/LibraryManager.h>
#include <psgLib/psgLib.h>
#include <AgentTools.h>
#include <fstream>
#include <regex>
#include <sstream>

// Writes this test DLL's leak report, <DLL name>.leaks.txt, when the tests finish (Debug builds; see System/LeakReport.h)
#include <System/LeakReport.h>
WBFL_TEST_LEAK_REPORT();

using namespace Microsoft::VisualStudio::CppUnitTestFramework;
using namespace PGSuperUnitTests;

namespace
{
   void IsThisDll() {}

   // What the document's proxy agent (CPGSuperDocProxyAgent) gives the other agents in BridgeLink. There are no windows, so it doesn't have
   // IUIEvents, the same as in TOGA. The agents must work without it.
   class SessionAgent : public WBFL::EAF::Agent, public IVersionInfo, public IDocumentType, public IUpdateTemplates
   {
   public:
      explicit SessionAgent(ProjectType type) : m_Type(type) {}

      std::_tstring GetName() const override { return _T("PGSuper Session Agent"); }
      CLSID GetCLSID() const override
      {
         // {5B6E1F0A-2D7C-4E0B-9C55-7A1D3F2B8E46}
         static constexpr CLSID clsid{ 0x5b6e1f0a, 0x2d7c, 0x4e0b, { 0x9c, 0x55, 0x7a, 0x1d, 0x3f, 0x2b, 0x8e, 0x46 } };
         return clsid;
      }
      bool RegisterInterfaces() override
      {
         EAF_AGENT_REGISTER_INTERFACES;
         REGISTER_INTERFACE(IVersionInfo);
         REGISTER_INTERFACE(IDocumentType);
         REGISTER_INTERFACE(IUpdateTemplates);
         return true;
      }

      CString GetVersionString(bool) override { return _T("Version 0.0.0"); }
      CString GetVersion(bool) override { return _T("0.0.0"); }

      bool IsPGSuperDocument() const override { return m_Type == ProjectType::PGSuper; }
      bool IsPGSpliceDocument() const override { return m_Type == ProjectType::PGSplice; }

      bool UpdatingTemplates() override { return false; }

   private:
      ProjectType m_Type;
   };

   class Recorder : public WBFL::EAF::LoggingNotificationService
   {
   public:
      explicit Recorder(std::shared_ptr<std::vector<std::_tstring>> pMessages) : m_pMessages(std::move(pMessages)) {}
      void Notify(WBFL::EAF::NotificationSeverity severity, const std::_tstring& message) override
      {
         LoggingNotificationService::Notify(severity, message);
         m_pMessages->push_back(message);
      }

   private:
      std::shared_ptr<std::vector<std::_tstring>> m_pMessages;
   };

   std::filesystem::path GetProgramFolder()
   {
      wchar_t module[MAX_PATH];
      ::GetModuleFileNameW(::GetModuleHandleW(L"PGSuperLibrary.dll"), module, MAX_PATH);
      return std::filesystem::path(module).parent_path();
   }
}

ComObjects::ComObjects()
{
   HMODULE hModule = nullptr;
   ::GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(&IsThisDll), &hModule);
   wchar_t file[MAX_PATH];
   ::GetModuleFileNameW(hModule, file, MAX_PATH);

   ACTCTXW context{ sizeof(ACTCTXW), ACTCTX_FLAG_RESOURCE_NAME_VALID };
   context.lpSource = file;
   context.lpResourceName = ISOLATIONAWARE_MANIFEST_RESOURCE_ID;
   m_hContext = ::CreateActCtxW(&context);
   Assert::IsTrue(m_hContext != INVALID_HANDLE_VALUE, L"The manifest can't be used");
   ::ActivateActCtx(m_hContext, &m_Cookie);
   m_bInitialized = SUCCEEDED(::CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));
}

ComObjects::~ComObjects()
{
   if (m_bInitialized) ::CoUninitialize();
   ::DeactivateActCtx(0, m_Cookie);
   ::ReleaseActCtx(m_hContext);
}

ProjectSession::ProjectSession(const std::filesystem::path& file, const std::function<void(psgLibraryManager&)>& fillMasterLibrary, LibraryConflictChoice conflictChoice)
{
   const auto type = _tcsicmp(file.extension().c_str(), _T(".spl")) == 0 ? ProjectType::PGSplice : ProjectType::PGSuper;
   const auto& agentCategory = type == ProjectType::PGSplice ? CATID_PGSpliceAgent : CATID_PGSuperAgent;

   if (WBFL::EAF::ComponentManager::GetInstance().GetComponents(CATID_PGSuperAgent).empty()) // otherwise another session has loaded them
      WBFL::EAF::LoadComponentManifests({ GetProgramFolder() }, L".Manifest.PGSuper");
   Assert::IsTrue(SUCCEEDED(PGS::Library::BeamFamilyManager::Init(type == ProjectType::PGSplice ? CATID_PGSpliceBeamFamily : CATID_PGSuperBeamFamily)));

   // An empty master library, unless the test fills it: a project file has all of the library entries it uses.
   m_pLibraryManager = std::make_unique<psgLibraryManager>();
   fillMasterLibrary(*m_pLibraryManager);
   m_pLibraryManager->EnableEditingForAllEntries(false);

   std::vector<std::shared_ptr<WBFL::EAF::Agent>> agents;
   for (const auto& component : WBFL::EAF::FindComponents(agentCategory, { GetProgramFolder() }))
   {
      // these work with the program's windows and command line
      if (component.dll.find(_T("GraphingAgent")) != std::_tstring::npos || component.dll.find(_T("TestAgent")) != std::_tstring::npos)
         continue;

      agents.push_back(WBFL::EAF::ComponentManager::GetInstance().CreateComponent<WBFL::EAF::Agent>(component));
      Assert::IsTrue(agents.back() != nullptr, component.dll.c_str());
   }
   Assert::IsFalse(agents.empty(), L"There are no agents. Run BridgeLinkManifestBuilder.exe in the folder of the DLLs once: it writes Application.Manifest.PGSuper");
   agents.push_back(std::make_shared<SessionAgent>(type));
   m_pDocument = std::make_unique<WBFL::EAF::HeadlessDocument>(WBFL::EAF::DocumentFormat{ type == ProjectType::PGSplice ? _T("PGSplice") : _T("PGSuper"), 3.0, _T("0.0.0"), 1.0 }, agents);

   auto pNotifications = std::make_shared<Recorder>(m_pMessages);
   psglibSetLibraryConflictChoice(*pNotifications, conflictChoice);
   m_pDocument->SetNotificationService(pNotifications);

   GET_IFACE2(GetBroker(), ILibrary, pLibrary);
   pLibrary->SetLibraryManager(m_pLibraryManager.get());

   // files of old versions have the project agent under another identifier (CPGSDocBase::CreateBroker)
   GetBroker()->AddMappedCLSID(_T("{59D50426-265C-11D2-8EB0-006097DF3C68}"), _T("{256B5B5B-762C-4693-8802-6B0351290FEA}"));

   m_pDocument->Open(file);

   GET_IFACE2(GetBroker(), IBridgeDescription, pBridge); // data of an agent that isn't there is set aside without an error
   Assert::IsTrue(0 < pBridge->GetBridgeDescription()->GetGirderGroupCount(), L"The file has no bridge that this session can read");
}

ProjectSession::~ProjectSession() = default;

std::filesystem::path ProjectSession::GetModelFolder()
{
   return std::filesystem::path(__FILE__).parent_path() / L"Models";
}

ChangedModel::ChangedModel(const wchar_t* model, const Changes& changes, const wchar_t* name) :
   m_Path(std::filesystem::temp_directory_path() / (std::wstring(L"ChangedModel") + name + std::to_wstring(::GetCurrentProcessId()) + std::filesystem::path(model).extension().wstring()))
{
   std::ifstream stream(ProjectSession::GetModelFolder() / model, std::ios::binary);
   std::stringstream original;
   original << stream.rdbuf();
   auto content = original.str();
   for (const auto& [pattern, text] : changes)
   {
      auto changed = std::regex_replace(content, std::regex(pattern), text);
      Assert::IsFalse(content == changed, L"The model doesn't have the text to change");
      content = std::move(changed);
   }
   std::ofstream(m_Path, std::ios::binary) << content;
}

ChangedModel::~ChangedModel()
{
   std::error_code ignored;
   std::filesystem::remove(m_Path, ignored);
}
