#pragma once

#include <imgui.h>
#include <tinyxml2.h>
#include <cstdint>
#include <string>
#include <vector>

namespace BIEngine { class GameLogic; }

namespace BIEngine::GraphDebug {
constexpr uint32_t NoActor = UINT32_MAX;
void Capture(const BIEngine::GameLogic& game, uint32_t actorId, tinyxml2::XMLDocument& document);

struct View {
   uint32_t actor = NoActor;
   ImVec2 pan{};
   void Draw(tinyxml2::XMLElement* frame);
   void DrawWindow(const GameLogic& game);
};

class Pipe {
public:
   Pipe() = default;
   ~Pipe();
   Pipe(const Pipe&) = delete;
   Pipe& operator=(const Pipe&) = delete;
   void Close();
protected:
   void* m_handle = nullptr;
};

class Publisher : public Pipe {
public:
   void Update(const BIEngine::GameLogic& game);
private:
   bool m_connected = false;
};

class Subscriber : public Pipe {
public:
   static std::vector<uint32_t> Clients();
   bool Connect(uint32_t pid);
   void Poll(uint32_t actor);
   bool Connected() const { return m_handle != nullptr; }
   tinyxml2::XMLDocument frame;
   std::string status;
private:
   void Lost(const char* reason);
   bool m_pending = false;
   uint64_t m_requested = 0;
};

class RemoteView {
public:
   void Draw();
   void Close() { m_client.Close(); }

private:
   Subscriber m_client;
   View m_liveView;
   uint32_t m_clientId = 0;
};
} // namespace BIEngine::GraphDebug
