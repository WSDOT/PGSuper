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
#include "resource.h"
#include "PGSuperPluginMgr.h"
#include "PluginCall.h"
#include <EAF\EAFApp.h>
#include <EAF\NotificationService.h>
#include <algorithm>
#include <set>

namespace
{
   // Starts a plug-in. One that fails is left out of the menu, and the others still work.
   template <class T>
   bool StartPlugin(T& plugin, const std::_tstring& name, UINT commandID)
   {
      if (PGS::TryPlugin(name, [&] { plugin.Init(commandID); })) return true;

      EAFGetApp()->GetNotificationService().Notify(WBFL::EAF::NotificationSeverity::Warning,
         std::format(_T("The plug-in \"{}\" couldn't be started, so it isn't in the menu. The reason is in the log."), name));
      return false;
   }

   // Runs the plug-in that has a menu command
   template <class R, class F>
   void RunPlugin(const std::vector<R>& records, UINT commandID, F&& run)
   {
      auto found = std::find_if(records.begin(), records.end(), [commandID](const auto& record) { return record.commandID == commandID; });
      if (found != records.end())
      {
         auto plugin = found->Plugin; // keeps it while it runs
         PGS::CallPlugin(found->Name, [&] { run(*plugin); });
      }
   }

   template <class R>
   void LoadDocumentationMap(const std::vector<R>& records)
   {
      for (const auto& record : records)
      {
         auto pDocumentation = std::dynamic_pointer_cast<PGS::IPluginDocumentation>(record.Plugin);
         if (!pDocumentation) continue;
         PGS::TryPlugin(record.Name, [&]
         {
            try
            {
               pDocumentation->LoadDocumentationMap();
            }
            catch (const WBFL::EAF::XUnwind& e) // the plug-in works without its help topics
            {
               WBFL_LOG(_T("PGS.Plugins"), Warning, _T("The help topics of the plug-in {} can't be read"), record.Name);
               WBFL::System::Logger::Exception(_T("PGS.Plugins"), e, WBFL::System::LogSeverity::Warning);
            }
         });
      }
   }
}

CPGSuperPluginMgrBase::CPGSuperPluginMgrBase()
{
}

bool CPGSuperPluginMgrBase::LoadPlugins()
{
   AFX_MANAGE_STATE(AfxGetStaticModuleState());
   CWinApp* pApp = AfxGetApp();

   CWaitCursor cursor;

   // Load Importers
   UINT cmdImporter = FIRST_DATA_IMPORTER_PLUGIN;
   std::set<CLSID> loaded; // a plug-in that two manifests list must not be in the menu twice
   auto components = WBFL::EAF::ComponentManager::GetInstance().GetComponents(GetImporterCATID());
   for(const auto& component : components)
   {
      if (LAST_DATA_IMPORTER_PLUGIN <= cmdImporter)
      {
         AfxMessageBox(_T("The maximum number of data importers has been exceeded."));
         break; // get out of while loop
      }

      if (!loaded.insert(component.clsid).second)
      {
         WBFL::EAF::LogDuplicateComponent(component);
         continue;
      }

      LPOLESTR pszCLSID;
      ::StringFromCLSID(component.clsid, &pszCLSID);
      CString strState = pApp->GetProfileString(_T("Plugins"), OLE2T(pszCLSID), _T("Enabled"));

      if (strState.CompareNoCase(_T("Enabled")) == 0)
      {
         auto importer = WBFL::EAF::ComponentManager::GetInstance().CreateComponent<PGS::IDataImporter>(component);
         if (importer)
         {
            WBFL::System::Logger::Debug(std::_tstring(_T("Importer Loaded: ")) + component.name + std::_tstring(_T(" from ") + component.dll));
            if (StartPlugin(*importer, component.name, cmdImporter))
            {
               ImporterRecord record;
               record.commandID = cmdImporter++;
               record.Plugin = importer;
               record.Name = component.name;

               HBITMAP hBmp = importer->GetBitmapHandle();
               record.Bitmap.Attach(hBmp);
               m_ImporterPlugins.push_back(record);
            }
         }
         else
         {
            CString strMsg;
            strMsg.Format(_T("Failed to load %s PGSuper Data Importer plug-in (%s).\n\nWould you like to disable this plug-in?"), component.name.c_str(),OLE2T(pszCLSID));
            if (AfxMessageBox(strMsg, MB_YESNO | MB_ICONQUESTION) == IDYES)
            {
               pApp->WriteProfileString(_T("Plugins"), OLE2T(pszCLSID), _T("Disabled"));
            }
         }
      }

      ::CoTaskMemFree((void*)pszCLSID);
   }

   // Load Exporters
   UINT cmdExporter = FIRST_DATA_EXPORTER_PLUGIN;
   components = WBFL::EAF::ComponentManager::GetInstance().GetComponents(GetExporterCATID());
   loaded.clear();
   for(const auto& component : components)
   {
      if (LAST_DATA_EXPORTER_PLUGIN <= cmdExporter)
      {
         AfxMessageBox(_T("The maximum number of data exporters has been exceeded."));
         break; // get out of the while loop
      }

      if (!loaded.insert(component.clsid).second)
      {
         WBFL::EAF::LogDuplicateComponent(component);
         continue;
      }

      LPOLESTR pszCLSID;
      ::StringFromCLSID(component.clsid, &pszCLSID);
      CString strState = pApp->GetProfileString(_T("Plugins"), OLE2T(pszCLSID), _T("Enabled"));

      if (strState.CompareNoCase(_T("Enabled")) == 0)
      {
         auto exporter = WBFL::EAF::ComponentManager::GetInstance().CreateComponent<PGS::IDataExporter>(component);
         if (exporter)
         {
            WBFL::System::Logger::Debug(std::_tstring(_T("Exporter Loaded: ")) + component.name + std::_tstring(_T(" from ") + component.dll));
            if (StartPlugin(*exporter, component.name, cmdExporter))
            {
               ExporterRecord record;
               record.commandID = cmdExporter++;
               record.Plugin = exporter;
               record.Name = component.name;

               HBITMAP hBmp = exporter->GetBitmapHandle();
               record.Bitmap.Attach(hBmp);
               m_ExporterPlugins.push_back(record);
            }
         }
         else
         {
            CString strMsg;
            strMsg.Format(_T("Failed to load %s PGSuper Data Export plug-in (%s).\n\nWould you like to disable this plug-in?"), component.name.c_str(),OLE2T(pszCLSID));
            if (AfxMessageBox(strMsg, MB_YESNO | MB_ICONQUESTION) == IDYES)
            {
               pApp->WriteProfileString(_T("Plugins"), OLE2T(pszCLSID), _T("Disabled"));
            }
         }
      }

      ::CoTaskMemFree((void*)pszCLSID);
   }

   return true;
}

void CPGSuperPluginMgrBase::UnloadPlugins()
{
   m_ImporterPlugins.clear();
   m_ExporterPlugins.clear();
}

IndexType CPGSuperPluginMgrBase::GetImporterCount()
{
   return m_ImporterPlugins.size();
}

IndexType CPGSuperPluginMgrBase::GetExporterCount()
{
   return m_ExporterPlugins.size();
}

std::shared_ptr<PGS::IDataImporter> CPGSuperPluginMgrBase::GetImporter(IndexType key, bool bByIndex) const
{
   if (bByIndex)
   {
      return m_ImporterPlugins[key].Plugin;
   }
   else
   {
      for( const auto& record : m_ImporterPlugins)
      {
         if (key == record.commandID)
         {
            return record.Plugin;
         }
      }
   }

   return nullptr;
}

std::shared_ptr<PGS::IDataExporter> CPGSuperPluginMgrBase::GetExporter(IndexType key, bool bByIndex) const
{
   if (bByIndex)
   {
      return m_ExporterPlugins[key].Plugin;
   }
   else
   {
      for(const auto& record : m_ExporterPlugins)
      {
         if (key == record.commandID)
         {
            return record.Plugin;
         }
      }
   }

   return nullptr;
}

UINT CPGSuperPluginMgrBase::GetImporterCommand(IndexType idx)
{
   return m_ImporterPlugins[idx].commandID;
}

UINT CPGSuperPluginMgrBase::GetExporterCommand(IndexType idx)
{
   return m_ExporterPlugins[idx].commandID;
}

const CBitmap* CPGSuperPluginMgrBase::GetImporterBitmap(IndexType idx)
{
   return &m_ImporterPlugins[idx].Bitmap;
}

const CBitmap* CPGSuperPluginMgrBase::GetExporterBitmap(IndexType idx)
{
   return &m_ExporterPlugins[idx].Bitmap;
}

void CPGSuperPluginMgrBase::Import(UINT commandID, std::shared_ptr<WBFL::EAF::Broker> pBroker) const
{
   RunPlugin(m_ImporterPlugins, commandID, [&pBroker](auto& importer) { importer.Import(pBroker); });
}

void CPGSuperPluginMgrBase::Export(UINT commandID, std::shared_ptr<WBFL::EAF::Broker> pBroker) const
{
   RunPlugin(m_ExporterPlugins, commandID, [&pBroker](auto& exporter) { exporter.Export(pBroker); });
}

void CPGSuperPluginMgrBase::LoadDocumentationMaps()
{
   LoadDocumentationMap(m_ImporterPlugins);
   LoadDocumentationMap(m_ExporterPlugins);
}

std::pair<WBFL::EAF::HelpResult,CString> CPGSuperPluginMgrBase::GetDocumentLocation(LPCTSTR lpszDocSetName,UINT nHID)
{
   CString strTargetDocSetName(lpszDocSetName);

   for (const auto& record : m_ImporterPlugins)
   {
      auto pDocumentation = std::dynamic_pointer_cast<PGS::IPluginDocumentation>(record.Plugin);
      if (pDocumentation)
      {
         auto strDocSetName = pDocumentation->GetDocumentationSetName();

         if (strDocSetName == strTargetDocSetName)
         {
            return pDocumentation->GetDocumentLocation(nHID);
         }
      }
   }

   for (const auto& record : m_ExporterPlugins)
   {
      auto pDocumentation = std::dynamic_pointer_cast<PGS::IPluginDocumentation>(record.Plugin);
      if (pDocumentation)
      {
         auto strDocSetName = pDocumentation->GetDocumentationSetName();

         if (strDocSetName == strTargetDocSetName)
         {
            return pDocumentation->GetDocumentLocation(nHID);
         }
      }
   }

   return { WBFL::EAF::HelpResult::DocSetNotFound,CString() };
}
