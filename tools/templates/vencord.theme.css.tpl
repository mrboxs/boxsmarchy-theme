/**
 * @name Boxsmarchy
 * @description Charcoal chat, graphite panels, and silver focus for Discord.
 * @author mrboxs
 * @version 1.0.0
 */

@media (forced-colors: none) {
  :is(.theme-dark, .theme-darker, .theme-midnight):not(:where(
    .custom-client-theme,
    .custom-theme-background,
    .custom-user-profile-theme,
    .high-contrast-mode,
    .high-contrast-mode *
  )) {
    --boxsmarchy-rail: {{ dark_background }};
    --boxsmarchy-chat: {{ background }};
    --boxsmarchy-panel: {{ discord.panel }};
    --boxsmarchy-raised: {{ lighter_background }};
    --boxsmarchy-hover: {{ discord.hover }};
    --boxsmarchy-selected: {{ discord.selected }};
    --boxsmarchy-line: {{ discord.line }};
    --boxsmarchy-control-line: {{ discord.control_line }};
    --boxsmarchy-silver: {{ accent }};
    --boxsmarchy-muted: {{ dark_foreground }};
    --boxsmarchy-blue: {{ blue }};
    --boxsmarchy-gold: {{ yellow }};

    --app-frame-background: var(--boxsmarchy-rail);
    --app-frame-border: var(--boxsmarchy-line);
    --background-base-lowest: var(--boxsmarchy-rail);
    --background-base-lower: var(--boxsmarchy-chat);
    --background-base-low: var(--boxsmarchy-panel);
    --background-surface-high: var(--boxsmarchy-raised);
    --background-surface-higher: {{ discord.raised }};
    --background-surface-highest: var(--boxsmarchy-selected);
    --bg-surface-raised: var(--boxsmarchy-raised);
    --background-code: var(--boxsmarchy-panel);
    --card-background-default: var(--boxsmarchy-raised);
    --background-mod-muted: var(--boxsmarchy-panel);
    --background-mod-subtle: var(--boxsmarchy-hover);
    --background-mod-normal: var(--boxsmarchy-selected);
    --background-mod-strong: {{ discord.strong }};

    --border-muted: var(--boxsmarchy-line);
    --border-subtle: var(--boxsmarchy-line);
    --border-normal: {{ discord.border }};
    --border-strong: var(--boxsmarchy-control-line);
    --border-focus: var(--boxsmarchy-silver);

    --text-strong: {{ foreground }};
    --text-default: {{ ui.text }};
    --text-subtle: {{ light_foreground }};
    --text-muted: var(--boxsmarchy-muted);
    --text-link: var(--boxsmarchy-blue);
    --icon-link: var(--text-link);
    --icon-strong: var(--boxsmarchy-silver);
    --icon-default: var(--text-subtle);
    --icon-subtle: var(--text-muted);
    --icon-muted: var(--text-muted);
    --channel-icon: var(--icon-muted);
    --channels-default: var(--text-subtle);
    --chat-text-muted: var(--text-muted);
    --channel-text-area-placeholder: var(--text-muted);

    --interactive-background-hover: color-mix(in srgb, var(--boxsmarchy-silver) 8%, transparent);
    --interactive-background-active: color-mix(in srgb, var(--boxsmarchy-silver) 16%, transparent);
    --interactive-background-selected: var(--boxsmarchy-selected);
    --interactive-text-default: var(--text-subtle);
    --interactive-text-hover: var(--text-default);
    --interactive-text-active: var(--text-strong);
    --interactive-icon-default: var(--icon-default);
    --interactive-icon-hover: var(--icon-strong);
    --interactive-icon-active: var(--text-strong);

    --input-background-default: var(--boxsmarchy-rail);
    --input-border-default: var(--boxsmarchy-control-line);
    --input-border-hover: var(--boxsmarchy-muted);
    --input-border-active: var(--boxsmarchy-silver);
    --input-placeholder-text-default: var(--text-muted);
    --chat-background-default: var(--boxsmarchy-raised);
    --chat-border: var(--boxsmarchy-line);

    --control-primary-background-default: {{ discord.button }};
    --control-primary-background-hover: {{ discord.button_hover }};
    --control-primary-background-active: {{ discord.button_pressed }};
    --control-primary-border-default: var(--boxsmarchy-control-line);
    --control-primary-border-hover: var(--boxsmarchy-muted);
    --control-primary-border-active: var(--boxsmarchy-silver);

    --message-background-hover: var(--boxsmarchy-panel);
    --message-highlight-background-default: var(--boxsmarchy-raised);
    --message-highlight-background-hover: var(--boxsmarchy-hover);
    --message-mentioned-background-default: color-mix(in srgb, var(--boxsmarchy-chat), var(--boxsmarchy-gold) 9%);
    --message-mentioned-background-hover: color-mix(in srgb, var(--boxsmarchy-chat), var(--boxsmarchy-gold) 13%);
    --icon-feedback-warning: var(--boxsmarchy-gold);
    --mention-background: color-mix(in srgb, var(--boxsmarchy-blue) 14%, transparent);
    --mention-foreground: {{ discord.mention }};
    --reaction-background-reacted-default: var(--boxsmarchy-selected);
    --reaction-background-reacted-hover: var(--background-mod-strong);
    --reaction-border-reacted-default: var(--boxsmarchy-muted);
    --reaction-text-reacted-default: var(--boxsmarchy-silver);

    --scrollbar-thin-thumb: var(--boxsmarchy-control-line);
    --scrollbar-auto-thumb: var(--boxsmarchy-control-line);
    --scrollbar-auto-scrollbar-color-thumb: var(--boxsmarchy-control-line);
    --scrollbar-auto-scrollbar-color-track: var(--boxsmarchy-chat);

    /* Match Discord's component names without depending on their build hashes. */
    & :is([class*="sidebarList_"], [class*="privateChannels_"]) {
      --background-base-lowest: var(--boxsmarchy-panel);
      --background-base-lower: var(--boxsmarchy-panel);
      background-color: var(--boxsmarchy-panel);
    }

    & nav[class*="guilds_"] {
      background-color: var(--boxsmarchy-rail);
    }

    & [class*="subtitleContainer_"] > [class*="title_"] {
      --__header-bar-background: var(--boxsmarchy-raised);
    }

    & [class*="chat_"] {
      --custom-channel-members-bg: var(--boxsmarchy-panel);
    }

    & [class*="botTagRegular_"] {
      --background-brand: var(--control-primary-background-default);
    }

    & :is([class*="modeSelected_"] [class*="link_"], [class*="interactiveSelected_"]) {
      box-shadow: inset 0 0 0 1px var(--boxsmarchy-control-line);
    }

    & [class*="modeMuted_"] :is([class*="name_"], [class*="icon_"]) {
      opacity: 0.85;
    }

    & form [class*="channelTextArea_"]:not(:where(
      [class*="channelTextAreaDisabled_"],
      [class*="error_"],
      [class*="highlighted_"]
    )) {
      border-color: var(--boxsmarchy-control-line);

      &:focus-within {
        border-color: var(--boxsmarchy-silver);
      }
    }

    & [class*="replying_"]:not([class*="mentioned_"])::before {
      background-color: var(--boxsmarchy-silver);
    }
  }
}
