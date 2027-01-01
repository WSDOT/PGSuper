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

#include <System/IStructuredLoad.h>
#include "resource.h"		// main symbols


#include <algorithm>
#include <PsgLib\LibraryManager.h>
#include <EAF\NotificationService.h>



// set help file location for dll.
bool PSGLIBFUNC WINAPI psglibSetHelpFileLocation(const std::_tstring& rpath);

// simple function to get the first entry out of 
std::_tstring PSGLIBFUNC WINAPI psglibGetFirstEntryName(const WBFL::Library::ILibrary& rlib);


// Fills pNames with the library entry names from the supplied libraries.
// Duplicate names are removed.
void PSGLIBFUNC WINAPI psglibCreateLibNameEnum( std::vector<std::_tstring>* pNames, const WBFL::Library::ILibrary& prjLib);

// simple class for storing conflict resolutions
class PSGLIBCLASS ConflictList
{
public:
   // add a conflict for the given library 
   void AddConflict(const WBFL::Library::ILibrary& rLib,
                    const std::_tstring& originalName, const std::_tstring& newName)
   {
      ConflictData dat;
      dat.OriginalName = originalName;
      dat.NewName = newName;
      std::_tstring type_name(rLib.GetDisplayName());
      m_Conflicts.insert(std::make_pair(type_name, dat));
   }

   // return true if a conflict exists for the given library and entry. 
   // Also return the new name and the library name if true
   bool IsConflict(const WBFL::Library::ILibrary& rLib, const std::_tstring& entryName, std::_tstring* pNewName) const
   {
      std::_tstring type_name(rLib.GetDisplayName());
      std::pair <ConflictIterator,ConflictIterator> ip = m_Conflicts.equal_range(type_name);
      bool found = false;
      for (ConflictIterator it=ip.first; it!=ip.second; it++)
      {
         if (entryName == it->second.OriginalName)
         {
            *pNewName = it->second.NewName;
            return true;
         }
      }
      return false;
   }

   // Returns true if the project uses an entry of the master library in place of one of its own
   bool AreEntriesReplaced() const
   {
      return std::any_of(m_Conflicts.begin(), m_Conflicts.end(), [](const auto& conflict) { return conflict.second.OriginalName == conflict.second.NewName; });
   }

   // Returns one line for each entry that tells what happened to it
   std::_tstring GetDescription() const
   {
      std::_tstring description;
      for (const auto& [library, data] : m_Conflicts)
      {
         if (!description.empty()) description += _T("\n");
         description += library + _T(" \"") + data.OriginalName + _T("\": ");
         description += data.OriginalName == data.NewName ? _T("the project uses the entry of the master library now, so its results can change") : _T("the project keeps its entry, which is named \"") + data.NewName + _T("\" now");
      }
      return description;
   }

   bool AreThereAnyConflicts() const
   {
      return !m_Conflicts.empty();
   }

private:
   struct ConflictData
   {
      std::_tstring OriginalName;
      std::_tstring NewName;
   };
   typedef std::multimap<std::_tstring, ConflictData> ConflictContainer;
   typedef ConflictContainer::const_iterator ConflictIterator;
   ConflictContainer m_Conflicts;
};

enum LibConflictOutcome {Rename, OverWrite};

// What to do with an entry of a project's libraries that has the same name as an entry of the master library, and other values
enum class LibraryConflictChoice
{
   Ask,         // ask the user for each entry. If nobody can answer (INotificationService::CanAsk), it is KeepProject
   KeepProject, // the project keeps its entry under a new name, such as "W74G (2)", so its results don't change
   UseMaster    // the project uses the entry of the master library, so its results can change
};

// Makes the choice before a project is opened, for a script, a command line option or another program. It stays until it is changed.
// Returns the choice from before, so the caller can put it back.
LibraryConflictChoice PSGLIBFUNC WINAPI psglibSetLibraryConflictChoice(WBFL::EAF::INotificationService& notifications, LibraryConflictChoice choice);

// Returns what happens to the entries of the next project. This is only Ask if there is somebody to ask.
LibraryConflictChoice PSGLIBFUNC WINAPI psglibGetLibraryConflictChoice(const WBFL::EAF::INotificationService& notifications);

// Adds the entries of a project's libraries to the master library. LibraryConflictChoice tells what happens to entries that have the same
// name and other values. An entry that the master library's can't replace (the user couldn't choose that either) always gets a new name.
bool PSGLIBFUNC WINAPI psglibDealWithLibraryConflicts(ConflictList* pList, psgLibraryManager* pMasterMgr, const psgLibraryManager& projectMgr,bool isImported,bool bForceUpdate,WBFL::EAF::INotificationService& notifications);
bool PSGLIBFUNC WINAPI psglibMakeSaveableCopy(const psgLibraryManager& libMgr, psgLibraryManager* ptempManager);

LibConflictOutcome PSGLIBFUNC WINAPI psglibResolveLibraryEntryConflict(const std::_tstring& strPublisher, const std::_tstring& strConfiguration, const std::_tstring& entryName, const std::_tstring& libName, const std::vector<std::_tstring>& keylists, bool isImported, const std::vector<std::unique_ptr<PGS::Library::DifferenceItem>>& vDifferences, bool bMustRename, std::_tstring* pNewName);

// Adds the library entries of a file to the library. Throws if the file can't be read or an entry can't be added. Nothing is added then.
void PSGLIBFUNC WINAPI psglibImportEntries(WBFL::System::IStructuredLoad* pStrLoad,psgLibraryManager* pLibMgr,WBFL::EAF::INotificationService& notifications);

// Use this function when reading library information from a project file. This function advances
// the structured load pointer to the beginning of the library information
void PSGLIBFUNC pgslibReadProjectDocHeader(LPCTSTR lpszRootNodeName,WBFL::System::IStructuredLoad* pLoad);

void PSGLIBFUNC pgslibReadLibraryDocHeader(WBFL::System::IStructuredLoad* pStrLoad,WBFL::EAF::UnitMode* pUnitsMode);

// These throw WBFL::System::XStructuredLoad if the library can't be read
void PSGLIBFUNC pgslibLoadLibrary(LPCTSTR strFileName,psgLibraryManager* pLibMgr,WBFL::EAF::UnitMode* pUnitMode, bool bIsMasterLibrary=true);
void PSGLIBFUNC pgslibLoadLibrary(WBFL::System::IStructuredLoad* pStrLoad,psgLibraryManager* pLibMgr,WBFL::EAF::UnitMode* pUnitMode, bool bIsMasterLibrary=true);

/////////////////////////////////////////////////////////////////////////////

//{{AFX_INSERT_LOCATION}}
// Microsoft Developer Studio will insert additional declarations immediately before the previous line.
