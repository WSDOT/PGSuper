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

// PsgLib.cpp : Defines the initialization routines for the DLL.
//

#include "stdafx.h"
#include "resource.h"

#include <initguid.h>

#include "CLSID.h"

#include <PsgLib\PsgLib.h>
#include <WBFLTools\StructuredStorageComAdapter.h>
#include <WBFLTools\StructuredStorageShim.h>
#include <PsgLib\DifferenceItem.h>
#include <PsgLib\PGSExceptions.h>
#include "LibraryEntryConflict.h"
#include <algorithm>
#include <format>
#include <functional>

#include <WBFLCOGO_i.c>
#include <WBFLGeometry_i.c>
#include <WBFLTools_i.c>
#include <Plugins\Beams.h>

#include <IFace\BeamFamily.h>
#include <IFace\BeamFactory.h>
#include <IFace\Project.h>
#include <IFace\DocumentType.h>
#include <Plugins\BeamFamilyCLSID.h>
#include "LibraryPluginApp.h"

#include <BridgeLinkCATID.h>

#include "PGSuperLibraryMgrCATID.h"
#include <Plugins\BeamFactoryCATID.h>
#include <PGSuperCatCom.h>
#include <PGSpliceCatCom.h>


#include "dllmain.h"

#include <EAF\EAFApp.h>
#include <EAF\EAFUtilities.h>
#include <EAF\EAFDisplayUnits.h>
#include <EAF\EAFDocument.h>

#include <EAF\ComponentModule.h>

WBFL::EAF::ComponentModule Module_;

EAF_BEGIN_OBJECT_MAP(ObjectMap)
EAF_OBJECT_ENTRY(CLSID_LibraryAppPlugin, CLibraryPluginApp)
EAF_END_OBJECT_MAP()

class CPsgLibApp : public CWinApp
{
public:
	CPsgLibApp();

// Overrides
	// ClassWizard generated virtual function overrides
	//{{AFX_VIRTUAL(CPsgLibApp)
	public:
	virtual BOOL InitInstance() override;
	virtual int ExitInstance() override;
	//}}AFX_VIRTUAL

	//{{AFX_MSG(CPsgLibApp)
		// NOTE - the ClassWizard will add and remove member functions here.
		//    DO NOT EDIT what you see in these blocks of generated code !
   afx_msg void OnHelp();
	//}}AFX_MSG
	DECLARE_MESSAGE_MAP()
};

/////////////////////////////////////////////////////////////////////////////
// CPsgLibApp

BEGIN_MESSAGE_MAP(CPsgLibApp, CWinApp)
	//{{AFX_MSG_MAP(CPsgLibApp)
		// NOTE - the ClassWizard will add and remove mapping macros here.
		//    DO NOT EDIT what you see in these blocks of generated code!
	//}}AFX_MSG_MAP
	ON_COMMAND(ID_HELP, OnHelp)
END_MESSAGE_MAP()

/////////////////////////////////////////////////////////////////////////////
// CPsgLibApp construction

CPsgLibApp::CPsgLibApp()
{
	// TODO: add construction code here,
	// Place all significant initialization in InitInstance
}

/////////////////////////////////////////////////////////////////////////////
// The one and only CPsgLibApp object

CPsgLibApp theApp;

/////////////////////////////////////////////////////////////////////////////
// CPsgLibApp initialization

BOOL CPsgLibApp::InitInstance()
{
   Module_.Init(ObjectMap);

   // enable use of activeX controls
   AfxEnableControlContainer();

   // This call will initialize the grid library
	GXInit();

   return CWinApp::InitInstance();
}

/////////////////////////////////////////////////////////////////////////////
// Special entry points required for inproc servers

int CPsgLibApp::ExitInstance() 
{
   Module_.Term();
   GXForceTerminate();
	return CWinApp::ExitInstance();
}

void CPsgLibApp::OnHelp()
{
   // must have a handler for ID_HELP otherwise CDialog::InitDialog() will hide the help button
}

std::_tstring psglibGetFirstEntryName(const WBFL::Library::ILibrary& rlib)
{
   WBFL::Library::KeyListType key_list;
   rlib.KeyList(key_list);
   ATLASSERT(key_list.size()>0);
   return key_list[0];
}

namespace
{
   // Returns the name with a number, such as "W74G (2)", that no entry has. Upper and lower case are the same, as in the dialog.
   std::_tstring GetNewEntryName(const std::_tstring& name, const WBFL::Library::KeyListType& usedNames)
   {
      for (int i = 2; ; i++)
      {
         const auto newName = std::format(_T("{} ({})"), name, i);
         if (std::none_of(usedNames.begin(), usedNames.end(), [&](const auto& used) { return _tcsicmp(used.c_str(), newName.c_str()) == 0; }))
            return newName;
      }
   }
}

namespace
{
   constexpr auto LibraryConflictQuestion = _T("PGS.LibraryConflict"); // INotificationService::SetAnswer
   constexpr auto KeepProjectAnswer = _T("KeepProject");
   constexpr auto UseMasterAnswer = _T("UseMaster");

   // What happened to an entry without asking the user. If there is a user, it is only logged: a message box for each entry would stop the
   // script that made the choice. The project agent lists all of the entries in the Status Center.
   void ReportLibraryConflict(WBFL::EAF::INotificationService& notifications, const std::_tstring& message)
   {
      if (notifications.CanAsk())
         WBFL_LOG(_T("PGS.Library"), Warning, _T("{}"), message);
      else
         notifications.Notify(WBFL::EAF::NotificationSeverity::Warning, message);
   }
}

LibraryConflictChoice WINAPI psglibGetLibraryConflictChoice(const WBFL::EAF::INotificationService& notifications)
{
   const auto answer = notifications.GetAnswer(LibraryConflictQuestion);
   if (answer == UseMasterAnswer) return LibraryConflictChoice::UseMaster;
   if (answer == KeepProjectAnswer || !notifications.CanAsk()) return LibraryConflictChoice::KeepProject;
   return LibraryConflictChoice::Ask;
}

LibraryConflictChoice WINAPI psglibSetLibraryConflictChoice(WBFL::EAF::INotificationService& notifications, LibraryConflictChoice choice)
{
   const auto answer = notifications.GetAnswer(LibraryConflictQuestion);
   const auto previous = answer == UseMasterAnswer ? LibraryConflictChoice::UseMaster : answer == KeepProjectAnswer ? LibraryConflictChoice::KeepProject : LibraryConflictChoice::Ask;
   switch (choice)
   {
   case LibraryConflictChoice::Ask:         notifications.SetAnswer(LibraryConflictQuestion, std::nullopt); break;
   case LibraryConflictChoice::KeepProject: notifications.SetAnswer(LibraryConflictQuestion, KeepProjectAnswer); break;
   case LibraryConflictChoice::UseMaster:   notifications.SetAnswer(LibraryConflictQuestion, UseMasterAnswer); break;
   }
   return previous;
}

// What adds the new entries to the master library, after the user has answered all questions about conflicts. Then an import is one step
// in the Undo list, and no edit is open while a window waits for the user. The entries of the project library must stay until then.
using NewEntries = std::vector<std::function<bool()>>;

template <class EntryType, class LibType>
bool do_deal_with_library_conflicts(ConflictList* pList, LibType* pMasterLib, const LibType& projectLib, const std::_tstring& publisher, const std::_tstring& configuration, const std::_tstring& libName, const EntryType& dummy, bool isImported,bool bForceUpdate, WBFL::EAF::INotificationService& notifications, NewEntries& newEntries)
{
   // loop over entries in project library and check to see if names are the same
   WBFL::Library::KeyListType project_keys;
   projectLib.KeyList(project_keys);
   // create a key list with all names in it for the sole purpose of dealing with 
   // name conflicts with newly added entries
   WBFL::Library::KeyListType master_keys;
   pMasterLib->KeyList(master_keys);
   master_keys.insert(master_keys.end(),project_keys.begin(),project_keys.end());

   for (WBFL::Library::KeyListIterator ik=project_keys.begin(); ik!=project_keys.end(); ik++)
   {
      const std::_tstring& name= *ik;
      const EntryType* pproject = 0;
      const EntryType* pmaster = pMasterLib->LookupEntry(name.c_str());
      if (pmaster!=0)
      {
         // name is the same, now compare contents
         pproject = projectLib.LookupEntry(name.c_str());
         ATLASSERT(pproject!=0);

         std::vector<std::unique_ptr<PGS::Library::DifferenceItem>> vDifferences;
         bool bMustRename = false;
         bool bSame = (bForceUpdate ? pmaster->IsEqual(*pproject) : pmaster->Compare(*pproject,vDifferences,bMustRename));
         if (!bSame)
         {
            // we have a conflict - ask user what he wants to do about it.
            if ( !bForceUpdate && vDifferences.size() == 0 )
            {
               // the library entry was lazy and didn't specify the exact nature of the conflict.
               // provide something to show in the conflict resolution dialog
               vDifferences.emplace_back(std::make_unique<PGS::Library::DifferenceStringItem>(_T("Unspecified conflicts"),_T(""),_T("")));
            }

            LibConflictOutcome res;
            std::_tstring new_name;

            if ( bForceUpdate )
            {
               res = OverWrite;
            }
            else if (const auto choice = psglibGetLibraryConflictChoice(notifications); choice == LibraryConflictChoice::UseMaster && !bMustRename)
            {
               res = OverWrite;
               ReportLibraryConflict(notifications, std::format(_T("The entry \"{}\" of the {} is different in the project and in the master library. The project uses the master library's entry now, so its results can change."), name, libName));
            }
            else if (choice != LibraryConflictChoice::Ask)
            {
               // The project keeps its own entry, under a new name, so its results don't change
               res = Rename;
               new_name = GetNewEntryName(name, master_keys);
               ReportLibraryConflict(notifications, std::format(_T("The entry \"{}\" of the {} is different in the project and in the master library. The project's entry has been renamed \"{}\"."), name, libName, new_name));
            }
            else
            {
               res = psglibResolveLibraryEntryConflict(publisher,configuration,name,libName,master_keys,isImported,vDifferences,bMustRename,&new_name);
            }

            vDifferences.clear();

            if (res==Rename)
            {
               // user wants to rename entry - add renamed entry to list
               if (pMasterLib->IsReservedName(new_name.c_str()) || pMasterLib->IsEntry(new_name.c_str()))
               {
                  return false;
               }
               newEntries.push_back([pMasterLib, pproject, new_name] { return pMasterLib->AddEntry(*pproject, new_name.c_str(), false); });

               master_keys.push_back(new_name);

               // now we have a conflict - need to save names so that we can update references
               pList->AddConflict(*pMasterLib, name, new_name);
            }
            else if (res==OverWrite)
            {
               // user wants to replace project entry with master - don't need to do anything
               pList->AddConflict(*pMasterLib, name, name);
            }
            else
            {
               ATLASSERT(false);
            }
         }
         pmaster->Release();
         pproject->Release();
      }
      else
      {
         // Project entry is totally unique. copy it into master library
         const EntryType* pproject = projectLib.LookupEntry(name.c_str());
         ATLASSERT(pproject!=0);
         if (pMasterLib->IsReservedName(name.c_str()))
         {
            return false;
         }
         newEntries.push_back([pMasterLib, pproject, name] { return pMasterLib->AddEntry(*pproject, name.c_str(), false); });

         pproject->Release();
      }
   }

   return true;
}

bool psglibDealWithLibraryConflicts(ConflictList* pList, psgLibraryManager* pMasterMgr, const psgLibraryManager& projectMgr, bool isImported, bool bForceUpdate, WBFL::EAF::INotificationService& notifications)
{
   // cycle through project library and see if entry names match master library. If the names
   // match and the entries are the same, no problem. If the entry names match and the entries are
   // different, we have a conflict

   std::_tstring strServer, strConfiguration, strLibFile;
   pMasterMgr->GetMasterLibraryInfo(strServer, strConfiguration, strLibFile);

   NewEntries newEntries;


     if (!do_deal_with_library_conflicts( pList, &(pMasterMgr->GetConcreteLibrary()), projectMgr.GetConcreteLibrary(), strServer, strConfiguration, _T("Concrete Library"), ConcreteLibraryEntry(),isImported,bForceUpdate,notifications,newEntries))
     {
        return false;
     }

     if (!do_deal_with_library_conflicts( pList, &(pMasterMgr->GetConnectionLibrary()), projectMgr.GetConnectionLibrary(), strServer, strConfiguration, _T("Connection Library"), ConnectionLibraryEntry(),isImported,bForceUpdate,notifications,newEntries))
     {
        return false;
     }

     if (!do_deal_with_library_conflicts( pList, &(pMasterMgr->GetGirderLibrary()),  projectMgr.GetGirderLibrary(), strServer, strConfiguration, _T("Girder Library"), GirderLibraryEntry(),isImported,bForceUpdate,notifications,newEntries))
     {
        return false;
     }

     if (!do_deal_with_library_conflicts( pList, &(pMasterMgr->GetDiaphragmLayoutLibrary()), projectMgr.GetDiaphragmLayoutLibrary(), strServer, strConfiguration, _T("Diaphragm Library"), DiaphragmLayoutEntry(),isImported,bForceUpdate,notifications,newEntries))
     {
        return false;
     }

     if (!do_deal_with_library_conflicts( pList, &(pMasterMgr->GetTrafficBarrierLibrary()), projectMgr.GetTrafficBarrierLibrary(), strServer, strConfiguration, _T("Traffic Barrier Library"), TrafficBarrierEntry(),isImported,bForceUpdate,notifications,newEntries))
     {
        return false;
     }

     if (!do_deal_with_library_conflicts( pList, pMasterMgr->GetSpecLibrary(), *(projectMgr.GetSpecLibrary()), strServer, strConfiguration, _T("Project Criteria Library"), SpecLibraryEntry(),isImported,bForceUpdate,notifications,newEntries))
     {
        return false;
     }

     if (!do_deal_with_library_conflicts( pList, pMasterMgr->GetLiveLoadLibrary(), *(projectMgr.GetLiveLoadLibrary()), strServer, strConfiguration, _T("User Defined Live Load Library"), LiveLoadLibraryEntry(),isImported,bForceUpdate,notifications,newEntries))
     {
        return false;
     }

     if (!do_deal_with_library_conflicts( pList, pMasterMgr->GetRatingLibrary(), *(projectMgr.GetRatingLibrary()), strServer, strConfiguration, _T("Rating Criteria Library"), RatingLibraryEntry(),isImported,bForceUpdate,notifications,newEntries))
     {
        return false;
     }

     if (!do_deal_with_library_conflicts( pList, pMasterMgr->GetDuctLibrary(), *(projectMgr.GetDuctLibrary()), strServer, strConfiguration, _T("Duct Library"), DuctLibraryEntry(),isImported,bForceUpdate,notifications,newEntries))
     {
        return false;
     }

     if (!do_deal_with_library_conflicts( pList, pMasterMgr->GetHaulTruckLibrary(), *(projectMgr.GetHaulTruckLibrary()), strServer, strConfiguration, _T("Haul Truck Library"), HaulTruckLibraryEntry(),isImported,bForceUpdate,notifications,newEntries))
     {
        return false;
     }

   bool bAdded = true;
   if (!newEntries.empty())
   {
      pMasterMgr->Change(_T("Import library entries"), [&] { bAdded = std::all_of(newEntries.begin(), newEntries.end(), [](const auto& add) { return add(); }); });
   }
   return bAdded;
}

bool do_make_saveable_copy(const WBFL::Library::ILibrary& lib, WBFL::Library::ILibrary* ptempLib)
{
   WBFL::Library::KeyListType key_list;
   lib.KeyList(key_list);
   for (WBFL::Library::KeyListIterator i = key_list.begin(); i!=key_list.end(); i++)
   {
      LPCTSTR key = i->c_str();
      // only copy entries to temp library if they are not read only, or if 
      // they are referenced
      if (lib.IsEditingEnabled(key) || lib.GetEntryRefCount(key)>0)
      {
         std::unique_ptr<WBFL::Library::LibraryEntry> pent(lib.CreateEntryClone(key));
         if (!ptempLib->AddEntry(*pent, key))
         {
            return false;
         }
      }
   }
   return true;
}


bool psglibMakeSaveableCopy(const psgLibraryManager& libMgr, psgLibraryManager* ptempManager)
{
   // concrete entries
   if (!do_make_saveable_copy(libMgr.GetConcreteLibrary(), &(ptempManager->GetConcreteLibrary())))
   {
      return false;
   }

   // connections
   if (!do_make_saveable_copy(libMgr.GetConnectionLibrary(), &(ptempManager->GetConnectionLibrary())))
   {
      return false;
   }

   // girders
   if (!do_make_saveable_copy(libMgr.GetGirderLibrary(), &(ptempManager->GetGirderLibrary())))
   {
      return false;
   }

   // diaphragms
   if (!do_make_saveable_copy(libMgr.GetDiaphragmLayoutLibrary(), &(ptempManager->GetDiaphragmLayoutLibrary())))
   {
      return false;
   }

   // traffic barriers
   if (!do_make_saveable_copy(libMgr.GetTrafficBarrierLibrary(), &(ptempManager->GetTrafficBarrierLibrary())))
   {
      return false;
   }

   // project criteria
   if (!do_make_saveable_copy( *(libMgr.GetSpecLibrary()), ptempManager->GetSpecLibrary()))
   {
      return false;
   }

   // user defined live load
   if (!do_make_saveable_copy( *(libMgr.GetLiveLoadLibrary()), ptempManager->GetLiveLoadLibrary()))
   {
      return false;
   }

   // rating specification
   if (!do_make_saveable_copy( *(libMgr.GetRatingLibrary()), ptempManager->GetRatingLibrary()))
   {
      return false;
   }

   // ducts
   if (!do_make_saveable_copy( *(libMgr.GetDuctLibrary()), ptempManager->GetDuctLibrary()))
   {
      return false;
   }

   // hauling trucks
   if (!do_make_saveable_copy( *(libMgr.GetHaulTruckLibrary()), ptempManager->GetHaulTruckLibrary()))
   {
      return false;
   }

   return true;
}

void psglibCreateLibNameEnum( std::vector<std::_tstring>* pNames, const WBFL::Library::ILibrary& prjLib)
{
   pNames->clear();

   // Get all the entires from the project library
   prjLib.KeyList( *pNames );
}

LibConflictOutcome psglibResolveLibraryEntryConflict(const std::_tstring& strPublisher, const std::_tstring& strConfiguration, const std::_tstring& entryName, const std::_tstring& libName, const std::vector<std::_tstring>& keylists, bool isImported,const std::vector<std::unique_ptr<PGS::Library::DifferenceItem>>& vDifferences,bool bMustRename,std::_tstring* pNewName)
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());

   CLibraryEntryConflict dlg(strPublisher, strConfiguration, entryName,libName, keylists, isImported, vDifferences, bMustRename);
   dlg.DoModal();

   CLibraryEntryConflict::OutCome outcom = dlg.m_OutCome;
   LibConflictOutcome result;

   if (outcom==CLibraryEntryConflict::Rename)
   {
      *pNewName = std::_tstring(dlg.m_NewName);
      result = Rename;
   }
   else if (outcom==CLibraryEntryConflict::OverWrite)
   {
      result = OverWrite;
   }
   else
   {
      ATLASSERT(false);
   }

   CEAFDocument* pDoc = EAFGetDocument();
   pDoc->SetModifiedFlag();

   return result;
}

void psglibImportEntries(IStructuredLoad* pStrLoad,psgLibraryManager* pLibMgr,WBFL::EAF::INotificationService& notifications)
{
   // Load the library data into a temporary library. Then deal with entry
   // conflict resolution.
   psgLibraryManager temp_manager;
   CStructuredLoad load( pStrLoad );
   temp_manager.LoadMe( &load );

   // merge project library into master library and deal with conflicts
   ConflictList the_conflict_list;
   if (!psglibDealWithLibraryConflicts(&the_conflict_list, pLibMgr, temp_manager,true,false,notifications))
   {
      PGS_THROW_UNWIND(ImportFailed, _T("The library entries weren't imported. One of them has a name that can't be used."));
   }
}

HRESULT pgslibReadProjectDocHeader(LPCTSTR lpszRootNodeName,IStructuredLoad* pStrLoad)
{
   HRESULT hr = pStrLoad->BeginUnit(lpszRootNodeName);
   if ( FAILED(hr) )
   {
      return hr;
   }

   Float64 ver;
   pStrLoad->get_Version(&ver);

   if ( 1.0 < ver )
   {
      CComVariant var;
      var.vt = VT_BSTR;
      hr = pStrLoad->get_Property(_T("Version"),&var);
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pStrLoad->BeginUnit(_T("Broker"));
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pStrLoad->BeginUnit(_T("Agent"));
      if ( FAILED(hr) )
      {
         return hr;
      }

      hr = pStrLoad->get_Property(_T("CLSID"),&var);
      if ( FAILED(hr) )
      {
         return hr;
      }
   }

   return S_OK;
}

HRESULT pgslibReadLibraryDocHeader(IStructuredLoad* pStrLoad,WBFL::EAF::UnitMode* pUnitsMode)
{
   USES_CONVERSION;

   AFX_MANAGE_STATE(AfxGetStaticModuleState());
   CString strAppUnit = AfxGetApp()->m_pszAppName;
   strAppUnit.Trim();
   strAppUnit.Replace(_T(" "),_T(""));
   pStrLoad->BeginUnit(strAppUnit); // it is ok if this fails as not all documents have this unit

   HRESULT hr = pStrLoad->BeginUnit(_T("LIBRARY_EDITOR"));
   if ( FAILED(hr) )
   {
      return hr;
   }

   Float64 ver;
   pStrLoad->get_Version(&ver);
   if (ver!=1.0)
   {
      return E_FAIL; // bad version
   }

   // editor units
   CComVariant var;
   var.vt = VT_BSTR;
   hr = pStrLoad->get_Property(_T("EDIT_UNITS"),&var);
   if ( FAILED(hr) )
   {
      return hr;
   }

   std::_tstring str(OLE2T(var.bstrVal));

   if (str==_T("US"))
   {
      *pUnitsMode = WBFL::EAF::UnitMode::US;
   }
   else
   {
      *pUnitsMode = WBFL::EAF::UnitMode::SI;
   }

   return S_OK;
}

void pgslibLoadLibrary(LPCTSTR strFileName,psgLibraryManager* pLibMgr,WBFL::EAF::UnitMode* pUnitMode, bool bIsMasterLibrary)
{
   CComPtr<IStructuredLoad> pStrLoad;
   WBFL::Tools::ThrowIfLoadFailed(pStrLoad.CoCreateInstance(CLSID_StructuredLoad));
   WBFL::Tools::ThrowIfLoadFailed(pStrLoad->Open(strFileName));
   pgslibLoadLibrary(pStrLoad,pLibMgr,pUnitMode, bIsMasterLibrary);
   WBFL::Tools::ThrowIfLoadFailed(pStrLoad->Close());
}

void pgslibLoadLibrary(IStructuredLoad* pStrLoad,psgLibraryManager* pLibMgr,WBFL::EAF::UnitMode* pUnitMode, bool bIsMasterLibrary)
{
   CStructuredLoad load(pStrLoad);

   // clear out library and load up new
   pLibMgr->ClearAllEntries();

   if (bIsMasterLibrary)
   {
      if (FAILED(pgslibReadLibraryDocHeader(pStrLoad, pUnitMode)))
      {
         THROW_LOAD(InvalidFileFormat, (&load));
      }
   }

   // load the library 
   pLibMgr->LoadMe(&load);

   if (bIsMasterLibrary)
   {
      pStrLoad->EndUnit(); // _T("LIBRARY_EDITOR")
   }
}
