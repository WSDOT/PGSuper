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

#include <PsgLib\PsgLibLib.h>
#include <PsgLib\LibraryManager.h>
#include <EAF\EditableInput.h>
#include <functional>
#include <vector>

/// The library entries as a part of an application's input, so what an edit does to them is checked, put back, undone and redone
/// together with the rest of the input. A project has its libraries in one with its bridge (CEditableProject), because the bridge has the
/// names of the entries it uses: a rename changes both. A library document has only this part.
///
/// The entries stay where they are in memory, also those that are deleted and put back, because others have pointers to them. An edit
/// copies only the entries that it changes (WBFL::Library::ILibrary::GetContents).
class PSGLIBCLASS CLibraryEditPart : public WBFL::EAF::EditPartBase
{
public:
   /// Called when entries have been put back. entries has those that have other values or another name than before, so the owner can
   /// tell who depends on them. In a rollback (bIsRollback) it must not throw: that ends the program.
   using Restored = std::function<void(const std::vector<const WBFL::Library::LibraryEntry*>& entries, bool bIsRollback)>;

   /// pLibraries is the owner's variable. It can be nullptr as long as the owner has no libraries. It must outlive this object.
   CLibraryEditPart(WBFL::EAF::EditableInput& owner, psgLibraryManager* const& pLibraries, Restored restored = {});

   bool IsChanged() const override;

protected:
   void BeginEdit() override;
   std::shared_ptr<void> GetAfter() const override;
   void Put(const std::shared_ptr<void>& value) override;
   void Rollback() noexcept override;

private:
   using Contents = WBFL::Library::LibraryManager::Contents;
   psgLibraryManager* const& m_pLibraries;
   Restored m_Restored;

   // The bridge can still use an entry that a rollback takes out of the library: the bridge is put back after the libraries. This keeps
   // the entry until the next edit.
   Contents m_RolledBack;

   void PutBack(const Contents& contents, bool bIsRollback);
};
