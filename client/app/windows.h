#ifndef NANOMMO_CLIENT_APP_WINDOWS_H_
#define NANOMMO_CLIENT_APP_WINDOWS_H_

#include <cstdint>
#include <optional>
#include <vector>

#include "client/figures/animator.h"
#include "client/net/link.h"
#include "client/net/predicted_bag.h"
#include "client/platform/input.h"
#include "client/render/renderer.h"
#include "client/ui/bag_window.h"
#include "client/ui/character_screen.h"
#include "client/ui/chat_window.h"
#include "client/ui/craft_window.h"
#include "client/ui/duel_window.h"
#include "client/ui/friends_page.h"
#include "client/ui/game_menu.h"
#include "client/ui/guild_window.h"
#include "client/ui/herald_window.h"
#include "client/ui/hotbar.h"
#include "client/ui/item_previews.h"
#include "client/ui/layout.h"
#include "client/ui/map.h"
#include "client/ui/meeting.h"
#include "client/ui/menu.h"
#include "client/ui/merchant_window.h"
#include "client/ui/party_window.h"
#include "client/ui/person_menu.h"
#include "client/ui/quest_window.h"
#include "client/ui/settings.h"
#include "client/ui/skill_creator.h"
#include "client/ui/skills_window.h"
#include "client/ui/talk_window.h"
#include "client/ui/trade_window.h"
#include "client/ui/trainer_window.h"
#include "common/content/content.h"
#include "common/protocol/nanommo.pb.h"

namespace nanommo {

/// Keeps references into content, which must outlive it.
struct Windows {
  explicit Windows(const Content& content);

  Windows(const Windows&) = delete;
  Windows& operator=(const Windows&) = delete;

  bool CloseTop();

  /// Handles the window keys, unless a text field has focus.
  void Keys();

  void Open(const Figure& npc, const protocol::Quests& quests);
  /// Leaves out what the NPC says for a quest.
  void OpenUsual(const Figure& npc);
  /// Leaves out quests, unless the NPC has only those.
  void OpenTrade(const Figure& npc);

  /// Opens the menu on another player.
  void Meet(const Figure& player);

  /// NPC whose window is open, or 0.
  uint32_t TalksTo() const;
  /// Whether Action::kUse belongs to an open window.
  bool Answers() const { return talk.open() || quest.open(); }

  /// Renders the 3D previews to textures. Call before BeginDrawing().
  void Render(const Renderer& renderer, const Content& content);

  /// Sends the actions of the windows, each merged into a copy of sent.
  Menu::Choice Build(Link& connection, const protocol::Input& sent,
                     const Company& company, const Content& content,
                     const Layout& layout,
                     const std::optional<protocol::ItemAction>& item_action,
                     Settings& settings, bool* reset_hotbar, Hotbar& hotbar,
                     const Input& input);

  Menu::Choice BuildMenu(Link& connection, const protocol::Input& sent,
                         const std::vector<Figure>& figures,
                         const Content& content,
                         const protocol::Inventory& shown, Settings& settings,
                         bool* reset_hotbar, Hotbar& hotbar,
                         const Input& input);

  void BuildPersonMenu(Link& connection, const protocol::Input& sent);

  void BuildMeetings(Link& connection, const protocol::Input& sent,
                     const Company& company);

  Menu menu;
  GameMenu game_menu;
  CharacterScreen character;
  BagWindow bag;
  ItemPreviews item_previews;
  GuildWindow guild;
  TradeWindow trade;
  DuelWindow duel;
  PartyWindow party;
  FriendsPage friends;
  ChatWindow chat;
  PersonMenu person;
  TalkWindow talk;
  TrainerWindow trainer;
  MerchantWindow merchant;
  HeraldWindow herald;
  QuestWindow quest;
  QuestLog quest_log;
  CraftWindow craft;
  SkillsWindow skills;
  SkillCreator skill_creator;
  PredictedBag predicted_bag;
  LandMap land_map;
  bool trading = false;
  bool chat_restored = false;
};

}  // namespace nanommo

#endif  // NANOMMO_CLIENT_APP_WINDOWS_H_
