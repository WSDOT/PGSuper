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

// PGSuper and PGSplice projects without windows, for tests: a file, the program's agents, and the Undo list

#include <EAF/HeadlessDocument.h>
#include <psgLib/psgLib.h>
#include <EAF/TxnManager.h>
#include <EAF/StatusCenter.h>
#include <filesystem>
#include <functional>
#include <memory>
#include <vector>

class psgLibraryManager;

namespace PGSuperUnitTests
{
   /// Lets a test create WBFL's COM objects. A program has WBFL.manifest in its own manifest. The program is Visual Studio's here, so the
   /// manifest in this DLL has to be activated.
   class ComObjects
   {
   public:
      ComObjects();
      ~ComObjects();
      ComObjects(const ComObjects&) = delete;
      ComObjects& operator=(const ComObjects&) = delete;

   private:
      HANDLE m_hContext;
      ULONG_PTR m_Cookie = 0;
      bool m_bInitialized;
   };

   enum class ProjectType { PGSuper, PGSplice };

   /// An open project. The agents are the real ones, so a test changes the project as the program does.
   class ProjectSession
   {
   public:
      /// Opens a file. Its extension tells what type of project it is (.pgs, .spl).
      explicit ProjectSession(const std::filesystem::path& file) : ProjectSession(file, [](psgLibraryManager&) {}) {}

      /// Opens a file after the master library has been filled, for tests of what happens when it has other entries than the file
      ProjectSession(const std::filesystem::path& file, const std::function<void(psgLibraryManager&)>& fillMasterLibrary, LibraryConflictChoice conflictChoice = LibraryConflictChoice::Ask);
      ~ProjectSession();

      const std::shared_ptr<WBFL::EAF::Broker>& GetBroker() const { return m_pDocument->GetBroker(); }
      WBFL::EAF::HeadlessDocument& GetDocument() const { return *m_pDocument; }
      WBFL::EAF::TxnManager& GetTxnManager() const { return m_pDocument->GetTransactionManager(); }

      /// Returns the messages that the user would have seen
      const std::vector<std::_tstring>& GetMessages() const { return *m_pMessages; }

      /// Returns the folder with the models of these tests
      static std::filesystem::path GetModelFolder();

   private:
      std::shared_ptr<std::vector<std::_tstring>> m_pMessages = std::make_shared<std::vector<std::_tstring>>();
      ComObjects m_ComObjects; // before the others, so it is destroyed after them
      std::unique_ptr<psgLibraryManager> m_pLibraryManager; // the agents use it until the document is gone
      std::unique_ptr<WBFL::EAF::HeadlessDocument> m_pDocument;
   };

   /// A copy of a model with other text in some places, for tests of files with problems. The copy is deleted with the object.
   class ChangedModel
   {
   public:
      using Changes = std::vector<std::pair<const char*, const char*>>; ///< regular expressions and the text for what they match

      ChangedModel(const wchar_t* model, const char* pattern, const char* text, const wchar_t* name = L"") : ChangedModel(model, Changes{ { pattern, text } }, name) {} ///< the name is for a second object in a test
      ChangedModel(const wchar_t* model, const Changes& changes, const wchar_t* name = L"");
      ~ChangedModel();
      ChangedModel(const ChangedModel&) = delete;
      ChangedModel& operator=(const ChangedModel&) = delete;

      const std::filesystem::path& GetPath() const { return m_Path; }

   private:
      std::filesystem::path m_Path;
   };
}
