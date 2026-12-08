#include "AnimationGraphDebug.h"
#include "AnimationGraphCanvas.h"
#include "../Actors/AnimationComponent.h"
#include "../EngineCore/GameLogic.h"

#include <windows.h>
#include <cstdio>

namespace BIEngine::GraphDebug {
namespace {
constexpr wchar_t PipeName[] = L"BIEngine.AnimationGraph.v1.";
constexpr wchar_t PipeDirectory[] = L"\\\\.\\pipe\\";
constexpr DWORD MaxMessage = 1024 * 1024;
constexpr uint64_t PollIntervalMs = 16;
constexpr uint64_t ResponseTimeoutMs = 2500;

std::wstring Path(uint32_t pid)
{
   return std::wstring(PipeDirectory) + PipeName + std::to_wstring(pid);
}

std::string Label(const tinyxml2::XMLElement& actor)
{
   return std::string(actor.Attribute("name")) + "  #" + std::to_string(actor.UnsignedAttribute("id"));
}
}

void Capture(const BIEngine::GameLogic& game, uint32_t actorId, tinyxml2::XMLDocument& document)
{
   document.Clear();
   auto* frame = document.NewElement("Frame");
   document.InsertEndChild(frame);
   for (const auto& entry : game.GetActors()) {
      const auto& actor = entry.second;
      auto component = actor->GetComponent<BIEngine::AnimationComponent>(BIEngine::AnimationComponent::g_CompId).Lock();
      if (!component || !component->GetActiveGraph()) {
         continue;
      }
      auto* item = frame->InsertNewChildElement("Actor");
      item->SetAttribute("id", static_cast<uint32_t>(actor->GetId()));
      item->SetAttribute("name", actor->GetName().CStr());
      if (actor->GetId() == actorId) {
         item->SetAttribute("path", component->GetGraphPath().CStr());
         auto* graph = component->GetActiveGraph();
         graph->WriteDebugSnapshot(*item, *component->GetAnimator());
         item->InsertEndChild(graph->GetDebugDefinition().DeepClone(&document));
      }
   }
}

void View::DrawWindow(const GameLogic& game)
{
   constexpr ImVec2 InitialSize{820, 560};
   ImGui::SetNextWindowSize(InitialSize, ImGuiCond_FirstUseEver);
   if (ImGui::Begin("Live Animation Graph")) {
      tinyxml2::XMLDocument frame;
      Capture(game, actor, frame);
      Draw(frame.RootElement());
   }
   ImGui::End();
}

void View::Draw(tinyxml2::XMLElement* frame)
{
   if (!frame) {
      return;
   }
   if (auto* message = frame->Attribute("error")) {
      ImGui::TextWrapped("%s", message);
      return;
   }
   tinyxml2::XMLElement* selected = nullptr;
   auto* first = frame->FirstChildElement("Actor");
   for (auto* a = first; a; a = a->NextSiblingElement("Actor")) {
      if (a->UnsignedAttribute("id") == actor) {
         selected = a;
         break;
      }
   }
   if (!first) {
      ImGui::TextUnformatted("No actors with an active animation graph.");
      return;
   }
   if (ImGui::BeginCombo("Actor", selected ? Label(*selected).c_str() : "Select an actor")) {
      for (auto* a = first; a; a = a->NextSiblingElement("Actor")) {
         if (ImGui::Selectable(Label(*a).c_str(), a == selected)) {
            actor = a->UnsignedAttribute("id");
            selected = a;
            pan = {};
         }
      }
      ImGui::EndCombo();
   }
   if (!selected || !selected->FirstChildElement("AnimationGraph")) {
      return;
   }
   auto* graph = selected->FirstChildElement("AnimationGraph");
   ImGui::TextWrapped("%s   version %016llx", selected->Attribute("path"), selected->Unsigned64Attribute("version"));
   const auto state = selected->UnsignedAttribute("state");
   const auto weight = selected->FloatAttribute("weight");
   ImGui::Text("State #%u   clip %.3f s   weight %.1f%%", state, selected->FloatAttribute("time"), weight * 100);
   for (auto* p = selected->FirstChildElement("Parameter"); p; p = p->NextSiblingElement("Parameter")) {
      ImGui::Text("%s = %.4g", p->Attribute("name"), p->FloatAttribute("value"));
   }
   if (auto* last = selected->FirstChildElement("LastTransition")) {
      ImGui::Text("Last transition #%u: %u -> %u", last->UnsignedAttribute("id"), last->UnsignedAttribute("from"), state);
      if (last->BoolAttribute("atEnd")) {
         ImGui::SameLine();
         ImGui::TextUnformatted("(clip end)");
      }
      for (auto* c = last->FirstChildElement("Trigger"); c; c = c->NextSiblingElement("Trigger")) {
         ImGui::Text("Triggered: %s %.4g %s %.4g", c->Attribute("name"), c->FloatAttribute("actual"),
            c->Attribute("op"), c->FloatAttribute("threshold"));
      }
      if (last->BoolAttribute("blending")) {
         if (last->BoolAttribute("frozen")) {
            ImGui::Text("Frozen blended pose: %.1f%%", (1 - weight) * 100);
         } else {
            ImGui::Text("Source clip %.3f s   weight %.1f%%", last->FloatAttribute("sourceTime"), (1 - weight) * 100);
         }
      }
   }
   tinyxml2::XMLElement* selection = nullptr;
   DrawAnimationGraphCanvas(graph, pan, selection, state, selected);
}

Pipe::~Pipe() { Close(); }
void Pipe::Close()
{
   if (m_handle) {
      CloseHandle(m_handle);
      m_handle = nullptr;
   }
}

void Publisher::Update(const BIEngine::GameLogic& game)
{
   if (!m_handle) {
      HANDLE handle = CreateNamedPipeW(Path(GetCurrentProcessId()).c_str(), PIPE_ACCESS_DUPLEX,
         PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_NOWAIT | PIPE_REJECT_REMOTE_CLIENTS,
         1, MaxMessage, sizeof(uint32_t), 0, nullptr);
      if (handle == INVALID_HANDLE_VALUE) {
         return;
      }
      m_handle = handle;
      m_connected = false;
   }
   if (!m_connected) {
      m_connected = ConnectNamedPipe(m_handle, nullptr) || GetLastError() == ERROR_PIPE_CONNECTED;
      if (!m_connected) {
         if (GetLastError() == ERROR_NO_DATA) {
            DisconnectNamedPipe(m_handle);
         }
         return;
      }
   }
   DWORD available = 0;
   if (!PeekNamedPipe(m_handle, nullptr, 0, nullptr, &available, nullptr)) {
      if (GetLastError() == ERROR_PIPE_LISTENING) {
         m_connected = false;
         return;
      }
      Close();
      return;
   }
   if (!available) {
      return;
   }
   uint32_t actor;
   DWORD bytes = 0;
   if (!ReadFile(m_handle, &actor, sizeof(actor), &bytes, nullptr) || bytes != sizeof(actor)) {
      Close();
      return;
   }
   tinyxml2::XMLDocument frame;
   Capture(game, actor, frame);
   tinyxml2::XMLPrinter printer(nullptr, true);
   frame.Print(&printer);
   const char* data = printer.CStr();
   auto size = static_cast<DWORD>(printer.CStrSize());
   if (size > MaxMessage) {
      static constexpr char TooLarge[] = "<Frame error='Debug frame exceeds the pipe message limit.'/>";
      data = TooLarge;
      size = sizeof(TooLarge);
   }
   if (!WriteFile(m_handle, data, size, &bytes, nullptr) || bytes != size) {
      Close();
   }
}

std::vector<uint32_t> Subscriber::Clients()
{
   std::vector<uint32_t> result;
   WIN32_FIND_DATAW entry{};
   HANDLE search = FindFirstFileW((std::wstring(PipeDirectory) + PipeName + L"*").c_str(), &entry);
   if (search != INVALID_HANDLE_VALUE) {
      do {
         wchar_t* end = nullptr;
         auto pid = wcstoul(entry.cFileName + wcslen(PipeName), &end, 10);
         if (pid && end && !*end) {
            result.push_back(pid);
         }
      } while (FindNextFileW(search, &entry));
      FindClose(search);
   }
   return result;
}

void Subscriber::Lost(const char* reason)
{
   Close();
   frame.Clear();
   status = reason;
}

bool Subscriber::Connect(uint32_t pid)
{
   Lost("");
   auto handle = CreateFileW(Path(pid).c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING, 0, nullptr);
   if (handle == INVALID_HANDLE_VALUE) {
      status = "Client unavailable or already attached.";
      return false;
   }
   m_handle = handle;
   DWORD mode = PIPE_READMODE_MESSAGE | PIPE_NOWAIT;
   if (!SetNamedPipeHandleState(handle, &mode, nullptr, nullptr)) {
      Lost("Could not configure the debug connection.");
      return false;
   }
   m_pending = false;
   m_requested = 0;
   return true;
}

void Subscriber::Poll(uint32_t actor)
{
   if (!m_handle) {
      return;
   }
   DWORD available = 0, bytes = 0;
   const auto now = GetTickCount64();
   if (!PeekNamedPipe(m_handle, nullptr, 0, nullptr, &available, nullptr) || available > MaxMessage) {
      Lost("Client disconnected.");
      return;
   }
   if (available) {
      std::vector<char> message(available);
      if (!ReadFile(m_handle, message.data(), available, &bytes, nullptr) || !bytes ||
          frame.Parse(message.data(), bytes) != tinyxml2::XML_SUCCESS || !frame.FirstChildElement("Frame")) {
         Lost("Invalid animation debug frame.");
         return;
      }
      m_pending = false;
   }
   if (m_pending && now - m_requested > ResponseTimeoutMs) {
      Lost("Client stopped responding.");
      return;
   }
   if (!m_pending && now - m_requested >= PollIntervalMs) {
      if (!WriteFile(m_handle, &actor, sizeof(actor), &bytes, nullptr) || bytes != sizeof(actor)) {
         Lost("Client disconnected.");
         return;
      }
      m_requested = now;
      m_pending = true;
   }
}

void RemoteView::Draw()
{
   const std::string label = m_client.Connected() ? std::to_string(m_clientId) : "Select running client";
   if (ImGui::BeginCombo("Game client (PID)", label.c_str())) {
      const auto clients = Subscriber::Clients();
      if (clients.empty()) {
         ImGui::TextUnformatted("No local game clients available.");
      }
      for (const auto pid : clients) {
         if (ImGui::Selectable(std::to_string(pid).c_str(), pid == m_clientId) && m_client.Connect(pid)) {
            m_clientId = pid;
            m_liveView = {};
         }
      }
      ImGui::EndCombo();
   }
   if (m_client.Connected()) {
      ImGui::SameLine();
      if (ImGui::Button("Disconnect")) {
         m_client.Close();
         return;
      }
      m_client.Poll(m_liveView.actor);
      m_liveView.Draw(m_client.frame.RootElement());
   }
   if (!m_client.status.empty()) {
      ImGui::TextUnformatted(m_client.status.c_str());
   }
}

} // namespace BIEngine::GraphDebug
