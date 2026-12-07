#include "gtest/gtest.h"

#include "../../BIEngine/Network/NetworkClient.h"
#include "../../BIEngine/Network/NetworkServer.h"

namespace {

class NetworkClient_NetworkServer : public testing::Test {
protected:
	void SetUp() override {
		// SocketUtil returns true on a WinSock error.
		ASSERT_FALSE(BIEngine::SocketUtil::Init());
	}

	void TearDown() override {
		EXPECT_FALSE(BIEngine::SocketUtil::Terminate());
	}
};

} // namespace

TEST_F(NetworkClient_NetworkServer, Connection) {
	BIEngine::NetworkServer server;
	ASSERT_TRUE(server.Init(40000, [](BIEngine::PeerId) {}, [](BIEngine::PeerId) {}));
	
	const BIEngine::SocketAddressPtr sockAddr = BIEngine::SocketUtil::CreateIPv4SocketFromString("127.0.0.1:40000");
	ASSERT_NE(sockAddr, nullptr);
	BIEngine::NetworkClient client;
	ASSERT_TRUE(client.Init(*sockAddr, []() {}, []() {}));

	EXPECT_EQ(client.GetState(), BIEngine::NetworkClient::State::SayingHello);
	EXPECT_EQ(server.GetConnectedClientsNum(), 0);

	float time = 0.0f;
	for (int i = 0; i < 10; ++i) {
		server.Update(time);
		client.Update(time);

		time += 0.5f;
	}

	EXPECT_EQ(client.GetState(), BIEngine::NetworkClient::State::Welcomed);
	EXPECT_EQ(server.GetConnectedClientsNum(), 1);
}

TEST_F(NetworkClient_NetworkServer, MultiplyClientConnection) {
	BIEngine::NetworkServer server;
	ASSERT_TRUE(server.Init(40000, [](BIEngine::PeerId) {}, [](BIEngine::PeerId) {}));

	constexpr int CLIENT_NUM = 5;

	const BIEngine::SocketAddressPtr sockAddr = BIEngine::SocketUtil::CreateIPv4SocketFromString("127.0.0.1:40000");
	ASSERT_NE(sockAddr, nullptr);
	BIEngine::NetworkClient client[CLIENT_NUM];
	
	for (int i = 0; i < CLIENT_NUM; ++i) {
		ASSERT_TRUE(client[i].Init(*sockAddr, []() {}, []() {}));
	}

	for (int i = 0; i < CLIENT_NUM; ++i) {
		EXPECT_EQ(client[i].GetState(), BIEngine::NetworkClient::State::SayingHello);
	}
	EXPECT_EQ(server.GetConnectedClientsNum(), 0);

	float time = 0.0f;
	for (int i = 0; i < 10; ++i) {
		server.Update(time);
		for (int i = 0; i < CLIENT_NUM; ++i) {
			client[i].Update(time);
		}

		time += 0.5f;
	}

	for (int i = 0; i < CLIENT_NUM; ++i) {
		EXPECT_EQ(client[i].GetState(), BIEngine::NetworkClient::State::Welcomed);
	}
	EXPECT_EQ(server.GetConnectedClientsNum(), CLIENT_NUM);
}

TEST_F(NetworkClient_NetworkServer, ClientSendPacket) {
	BIEngine::NetworkServer server;
	ASSERT_TRUE(server.Init(40000, [](BIEngine::PeerId) {}, [](BIEngine::PeerId) {}));

	const BIEngine::SocketAddressPtr sockAddr = BIEngine::SocketUtil::CreateIPv4SocketFromString("127.0.0.1:40000");
	ASSERT_NE(sockAddr, nullptr);
	BIEngine::NetworkClient client;
	ASSERT_TRUE(client.Init(*sockAddr, []() {}, []() {}));

	EXPECT_EQ(client.GetState(), BIEngine::NetworkClient::State::SayingHello);
	EXPECT_EQ(server.GetConnectedClientsNum(), 0);

	float time = 0.0f;
	for (int i = 0; i < 10; ++i) {
		server.Update(time);
		client.Update(time);

		time += 0.5f;
	}

	ASSERT_EQ(client.GetState(), BIEngine::NetworkClient::State::Welcomed);
	ASSERT_EQ(server.GetConnectedClientsNum(), 1);
	EXPECT_TRUE(server.IsClientConnected(client.GetClientId()));

	constexpr uint32_t PACKET_DATA[] = { 12345, 23455, 12421, 10245, 2454 };
	constexpr int PACKETS_NUM = sizeof(PACKET_DATA) / sizeof(uint32_t);

	for (int i = 0; i < PACKETS_NUM; ++i) {
		BIEngine::OutputMemoryBitStream packet;
		BIEngine::Serialize(packet, PACKET_DATA[i]);
		ASSERT_TRUE(client.SendPacket(packet));
	}

	server.Update(time);
	
	int cnt = 0;
	while (BIEngine::UniquePtr<BIEngine::InputMemoryBitStream> pStream = server.ReceivePacket(client.GetClientId())) {
		uint32_t packetData;
		BIEngine::Deserialize(*pStream, packetData);
		ASSERT_LT(cnt, PACKETS_NUM);
		EXPECT_EQ(packetData, PACKET_DATA[cnt]);

		++cnt;
	}

	EXPECT_EQ(client.GetState(), BIEngine::NetworkClient::State::Welcomed);
	EXPECT_EQ(server.GetConnectedClientsNum(), 1);
	EXPECT_EQ(cnt, PACKETS_NUM);
}

TEST_F(NetworkClient_NetworkServer, MultiplyClientSendPacket) {
	BIEngine::NetworkServer server;
	ASSERT_TRUE(server.Init(40000, [](BIEngine::PeerId) {}, [](BIEngine::PeerId) {}));

	constexpr int CLIENT_NUM = 5;

	const BIEngine::SocketAddressPtr sockAddr = BIEngine::SocketUtil::CreateIPv4SocketFromString("127.0.0.1:40000");
	ASSERT_NE(sockAddr, nullptr);
	BIEngine::NetworkClient client[CLIENT_NUM];

	for (int i = 0; i < CLIENT_NUM; ++i) {
		ASSERT_TRUE(client[i].Init(*sockAddr, []() {}, []() {}));
	}

	for (int i = 0; i < CLIENT_NUM; ++i) {
		EXPECT_EQ(client[i].GetState(), BIEngine::NetworkClient::State::SayingHello);
	}
	EXPECT_EQ(server.GetConnectedClientsNum(), 0);

	float time = 0.0f;
	for (int i = 0; i < 10; ++i) {
		server.Update(time);
		for (int i = 0; i < CLIENT_NUM; ++i) {
			client[i].Update(time);
		}

		time += 0.5f;
	}

	ASSERT_EQ(server.GetConnectedClientsNum(), CLIENT_NUM);
	for (int i = 0; i < CLIENT_NUM; ++i) {
		ASSERT_EQ(client[i].GetState(), BIEngine::NetworkClient::State::Welcomed);
		EXPECT_TRUE(server.IsClientConnected(client[i].GetClientId()));
	}

	constexpr uint32_t PACKET_DATA[] = { 12345, 23455, 12421, 10245, 2454 };
	constexpr int PACKETS_NUM = sizeof(PACKET_DATA) / sizeof(uint32_t);

	for (int i = 0; i < PACKETS_NUM; ++i) {
		BIEngine::OutputMemoryBitStream packet;
		BIEngine::Serialize(packet, PACKET_DATA[i]);
		ASSERT_TRUE(client[i].SendPacket(packet));
	}

	server.Update(time);

	int cnt = 0;
	for (int i = 0; i < server.GetConnectedClientsNum(); ++i) {
		while (BIEngine::UniquePtr<BIEngine::InputMemoryBitStream> pStream = server.ReceivePacket(client[i].GetClientId())) {
			uint32_t packetData;
			BIEngine::Deserialize(*pStream, packetData);
			ASSERT_LT(cnt, PACKETS_NUM);
			EXPECT_EQ(packetData, PACKET_DATA[cnt]);

			++cnt;
		}
	}

	for (int i = 0; i < CLIENT_NUM; ++i) {
		EXPECT_EQ(client[i].GetState(), BIEngine::NetworkClient::State::Welcomed);
	}
	EXPECT_EQ(server.GetConnectedClientsNum(), CLIENT_NUM);
	EXPECT_EQ(cnt, PACKETS_NUM);
}

TEST_F(NetworkClient_NetworkServer, ServerSendPacket) {
	BIEngine::NetworkServer server;
	ASSERT_TRUE(server.Init(40000, [](BIEngine::PeerId) {}, [](BIEngine::PeerId) {}));

	const BIEngine::SocketAddressPtr sockAddr = BIEngine::SocketUtil::CreateIPv4SocketFromString("127.0.0.1:40000");
	ASSERT_NE(sockAddr, nullptr);
	BIEngine::NetworkClient client;
	ASSERT_TRUE(client.Init(*sockAddr, []() {}, []() {}));

	EXPECT_EQ(client.GetState(), BIEngine::NetworkClient::State::SayingHello);
	EXPECT_EQ(server.GetConnectedClientsNum(), 0);

	float time = 0.0f;
	for (int i = 0; i < 10; ++i) {
		server.Update(time);
		client.Update(time);

		time += 0.5f;
	}

	ASSERT_EQ(client.GetState(), BIEngine::NetworkClient::State::Welcomed);
	ASSERT_EQ(server.GetConnectedClientsNum(), 1);
	EXPECT_TRUE(server.IsClientConnected(client.GetClientId()));

	constexpr uint32_t PACKET_DATA[] = { 12345, 23455, 12421, 10245, 2454 };
	constexpr int PACKETS_NUM = sizeof(PACKET_DATA) / sizeof(uint32_t);

	for (int i = 0; i < PACKETS_NUM; ++i) {
		BIEngine::OutputMemoryBitStream packet;
		BIEngine::Serialize(packet, PACKET_DATA[i]);
		ASSERT_TRUE(server.SendPacket(client.GetClientId(), packet));
	}

	client.Update(time);

	int cnt = 0;
	while (BIEngine::UniquePtr<BIEngine::InputMemoryBitStream> pStream = client.ReceivePacket()) {
		uint32_t packetData;
		BIEngine::Deserialize(*pStream, packetData);
		ASSERT_LT(cnt, PACKETS_NUM);
		EXPECT_EQ(packetData, PACKET_DATA[cnt]);

		++cnt;
	}

	EXPECT_EQ(client.GetState(), BIEngine::NetworkClient::State::Welcomed);
	EXPECT_EQ(server.GetConnectedClientsNum(), 1);
	EXPECT_EQ(cnt, PACKETS_NUM);
}

TEST_F(NetworkClient_NetworkServer, SendPacketSendPacketToMultiplyClient) {
	BIEngine::NetworkServer server;
	ASSERT_TRUE(server.Init(40000, [](BIEngine::PeerId) {}, [](BIEngine::PeerId) {}));

	constexpr int CLIENT_NUM = 5;

	const BIEngine::SocketAddressPtr sockAddr = BIEngine::SocketUtil::CreateIPv4SocketFromString("127.0.0.1:40000");
	ASSERT_NE(sockAddr, nullptr);
	BIEngine::NetworkClient client[CLIENT_NUM];

	for (int i = 0; i < CLIENT_NUM; ++i) {
		ASSERT_TRUE(client[i].Init(*sockAddr, []() {}, []() {}));
	}

	for (int i = 0; i < CLIENT_NUM; ++i) {
		EXPECT_EQ(client[i].GetState(), BIEngine::NetworkClient::State::SayingHello);
	}
	EXPECT_EQ(server.GetConnectedClientsNum(), 0);

	float time = 0.0f;
	for (int i = 0; i < 10; ++i) {
		server.Update(time);
		for (int i = 0; i < CLIENT_NUM; ++i) {
			client[i].Update(time);
		}

		time += 0.5f;
	}

	ASSERT_EQ(server.GetConnectedClientsNum(), CLIENT_NUM);
	for (int i = 0; i < CLIENT_NUM; ++i) {
		ASSERT_EQ(client[i].GetState(), BIEngine::NetworkClient::State::Welcomed);
		EXPECT_TRUE(server.IsClientConnected(client[i].GetClientId()));
	}

	constexpr uint32_t PACKET_DATA[] = { 12345, 23455, 12421, 10245, 2454 };
	constexpr int PACKETS_NUM = sizeof(PACKET_DATA) / sizeof(uint32_t);

	for (int i = 0; i < PACKETS_NUM; ++i) {
		BIEngine::OutputMemoryBitStream packet;
		BIEngine::Serialize(packet, PACKET_DATA[i]);
		ASSERT_TRUE(server.SendPacket(client[i].GetClientId(), packet));
	}

	for (int i = 0; i < CLIENT_NUM; ++i) {
		client[i].Update(time);
	}

	int cnt = 0;
	for (int i = 0; i < CLIENT_NUM; ++i) {
		while (BIEngine::UniquePtr<BIEngine::InputMemoryBitStream> pStream = client[i].ReceivePacket()) {
			uint32_t packetData;
			BIEngine::Deserialize(*pStream, packetData);
			ASSERT_LT(cnt, PACKETS_NUM);
			EXPECT_EQ(packetData, PACKET_DATA[cnt]);

			++cnt;
		}
	}

	for (int i = 0; i < CLIENT_NUM; ++i) {
		EXPECT_EQ(client[i].GetState(), BIEngine::NetworkClient::State::Welcomed);
	}
	EXPECT_EQ(server.GetConnectedClientsNum(), CLIENT_NUM);
	EXPECT_EQ(cnt, PACKETS_NUM);
}