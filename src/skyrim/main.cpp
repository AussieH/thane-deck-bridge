#include "Bridge.h"
#include "Events.h"

namespace
{
	void OnMessage(SKSE::MessagingInterface::Message* a_msg)
	{
		if (!a_msg) {
			return;
		}
		switch (a_msg->type) {
		case SKSE::MessagingInterface::kDataLoaded:
			thane::Bridge::Get().OnDataLoaded();
			thane::Events::Get().OnDataLoaded();
			break;
		case SKSE::MessagingInterface::kPreLoadGame:
			thane::Events::Get().OnPreLoadGame();
			break;
		case SKSE::MessagingInterface::kPostLoadGame:
		case SKSE::MessagingInterface::kNewGame:
			thane::Bridge::Get().OnGameLoaded();
			thane::Events::Get().OnGameLoaded();
			break;
		default:
			break;
		}
	}
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
	SKSE::InitInfo info;
	info.logName = "ThaneDeckBridge";
	info.logPattern = "[%Y-%m-%d %H:%M:%S] %l: %v";
	SKSE::Init(a_skse, info);

	const auto* plugin = SKSE::PluginDeclaration::GetSingleton();
	const auto  version = plugin ? plugin->GetVersion().string(".") : std::string("?");
	const auto  runtime = REL::Module::get().version().string(".");

	auto& bridge = thane::Bridge::Get();
	bridge.Start(version, runtime);
	logger::info("Thane Deck Bridge {} (protocol {}) on Skyrim {}, writing {}", version, thane::kProtocol, runtime, bridge.Dir().string());

	auto* messaging = SKSE::GetMessagingInterface();
	if (!messaging || !messaging->RegisterListener(OnMessage)) {
		logger::error("cannot listen for SKSE messages; the bridge will only report the main menu"sv);
	}
	return true;
}
