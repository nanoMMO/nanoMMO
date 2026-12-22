#ifndef NANOMMO_CLIENT_APP_WINDOWS_H_
#define NANOMMO_CLIENT_APP_WINDOWS_H_

#include <cstdint>
#include <vector>

#include "client/figures/animator.h"
#include "client/figures/item_previews.h"
#include "client/net/link.h"
#include "client/net/predicted_bag.h"
#include "client/render/renderer.h"
#include "client/ui/bag_window.h"
#include "client/ui/character_screen.h"
#include "client/ui/chat_window.h"
#include "client/ui/craft_window.h"
#include "client/ui/design_window.h"
#include "client/ui/duel_window.h"
#include "client/ui/game_menu.h"
#include "client/ui/guild_window.h"
#include "client/ui/help_window.h"
#include "client/ui/herald_window.h"
#include "client/ui/hotbar.h"
#include "client/ui/layout.h"
#include "client/ui/map.h"
#include "client/ui/menu.h"
#include "client/ui/merchant_window.h"
#include "client/ui/party_window.h"
#include "client/ui/quest_window.h"
#include "client/ui/settings.h"
#include "client/ui/skills_window.h"
#include "client/ui/talk_window.h"
#include "client/ui/trade_window.h"
#include "client/ui/trainer_window.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// The windows over the world. The content has to live as long as they do.
struct Windows {
  explicit Windows(const Content& content);

  Windows(const Windows&) = delete;
  Windows& operator=(const Windows&) = delete;

  /// The settings first, the character screen last. False when none was open.
  bool CloseTop();

  /// The keys that open and close windows, while the player isn't typing.
  void Keys();

  void Open(const Figure& npc);

  /// Into textures, before the frame.
  void Render(const Renderer& renderer);

  /// The modern look's menu over the whole screen, or the others' small one.
  void OpenMenu();

  /// Sends what the player asks for on top of sent, which keeps us moving.
  Menu::Choice Build(Link& connection, const protocol::Input& sent,
                     const std::vector<Figure>& figures, const Content& content,
                     const Layout& layout, uint32_t pick_up, Settings& settings,
                     bool* reset_hotbar, Hotbar& hotbar);

  /// The tab that's in front, with what it sends.
  Menu::Choice BuildMenu(Link& connection, const protocol::Input& sent,
                         const std::vector<Figure>& figures,
                         const protocol::Inventory& shown, Settings& settings,
                         bool* reset_hotbar, Hotbar& hotbar);

  /// The windows for who's met in the world.
  void BuildMeetings(Link& connection, const protocol::Input& sent,
                     const std::vector<Figure>& figures);

  /// Turns what opened a window of the other looks into its tab.
  void Gather();

  /// The tab they share at the help or at the settings, and closed when it's
  /// open there.
  void ToggleSettings(bool helps);

  Menu menu;
  GameMenu game_menu;
  HelpWindow help;
  CharacterScreen character;
  BagWindow bag;
  ItemPreviews item_previews;
  GuildWindow guild;
  TradeWindow trade;
  DuelWindow duel;
  PartyWindow party;
  ChatWindow chat;
  TalkWindow talk;
  TrainerWindow trainer;
  MerchantWindow merchant;
  DesignWindow design;
  HeraldWindow herald;
  QuestWindow quest;
  QuestLog quest_log;
  CraftWindow craft;
  SkillsWindow skills;
  PredictedBag predicted_bag;
  LandMap land_map;
  bool map_open = false;
  // As of last frame, for the bag to open as a trade does.
  bool trading = false;
  // The chat has the size the settings kept.
  bool chat_restored = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_WINDOWS_H_
