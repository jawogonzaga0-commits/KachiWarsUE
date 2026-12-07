import React, { useEffect, useMemo, useRef, useState } from 'react';
import { MessageSquare, Send, UserPlus, Users } from 'lucide-react';
import type {
  ChatMessage,
  OnlinePlayerPresence,
  PresenceStatus,
  UserProfile,
} from '../types';

interface SocialSidebarProps {
  open: boolean;
  user: UserProfile;
  onlinePlayers: OnlinePlayerPresence[];
  messages: ChatMessage[];
  activeMatchId: string | null;
  wsConnected: boolean;
  onAddFriend: (username: string) => Promise<void>;
  onSendChat: (channel: string, text: string) => void;
}

const STATUS_LABELS: Record<PresenceStatus, string> = {
  online: 'Online',
  in_queue: 'In Queue',
  champ_select: 'Champion Select',
  in_game: 'In Match',
  offline: 'Offline',
};

function formatTime(ts: number): string {
  const d = new Date(ts);
  const hh = String(d.getHours()).padStart(2, '0');
  const mm = String(d.getMinutes()).padStart(2, '0');
  return `${hh}:${mm}`;
}

export const SocialSidebar: React.FC<SocialSidebarProps> = ({
  open,
  user,
  onlinePlayers,
  messages,
  activeMatchId,
  wsConnected,
  onAddFriend,
  onSendChat,
}) => {
  const [friendInput, setFriendInput] = useState('');
  const [addingFriend, setAddingFriend] = useState(false);
  const [chatTab, setChatTab] = useState<'global' | 'lobby' | 'match'>('global');
  const [chatInput, setChatInput] = useState('');
  const messagesEndRef = useRef<HTMLDivElement | null>(null);

  // Auto-switch to Match chat when entering Champion Select
  useEffect(() => {
    if (activeMatchId) {
      setChatTab('match');
    } else if (chatTab === 'match') {
      setChatTab('global');
    }
  }, [activeMatchId]);

  const activeChannel =
    chatTab === 'match' && activeMatchId ? `match:${activeMatchId}` : chatTab;

  const visibleMessages = useMemo(() => {
    return messages.filter((m) => {
      if (chatTab === 'match' && activeMatchId) {
        return m.channel === `match:${activeMatchId}` || m.channel === 'match';
      }
      if (chatTab === 'lobby') {
        return m.channel === 'lobby';
      }
      return m.channel === 'global' || !m.channel;
    });
  }, [messages, chatTab, activeMatchId]);

  useEffect(() => {
    messagesEndRef.current?.scrollIntoView({ behavior: 'smooth', block: 'end' });
  }, [visibleMessages.length, chatTab]);

  const presenceByName = useMemo(() => {
    const map = new Map<string, OnlinePlayerPresence>();
    for (const p of onlinePlayers) {
      map.set(p.username.toLowerCase(), p);
    }
    return map;
  }, [onlinePlayers]);

  const friendEntries = useMemo(() => {
    return user.friends
      .map((name) => {
        const live = presenceByName.get(name.toLowerCase());
        return {
          username: name,
          status: (live?.status ?? 'offline') as PresenceStatus,
          rank: live?.rank,
        };
      })
      .sort((a, b) => {
        const score = (s: PresenceStatus) => (s === 'offline' ? 1 : 0);
        return score(a.status) - score(b.status) || a.username.localeCompare(b.username);
      });
  }, [user.friends, presenceByName]);

  const otherOnlinePlayers = useMemo(() => {
    const friendSet = new Set(user.friends.map((f) => f.toLowerCase()));
    return onlinePlayers.filter(
      (p) =>
        p.playerId !== user.playerId &&
        p.username.toLowerCase() !== user.username.toLowerCase() &&
        !friendSet.has(p.username.toLowerCase())
    );
  }, [onlinePlayers, user.friends, user.playerId, user.username]);

  const onlineFriendCount = friendEntries.filter((f) => f.status !== 'offline').length;

  const handleFriendSubmit = async (e: React.FormEvent) => {
    e.preventDefault();
    const trimmed = friendInput.trim();
    if (!trimmed || addingFriend) return;
    setAddingFriend(true);
    try {
      await onAddFriend(trimmed);
      setFriendInput('');
    } finally {
      setAddingFriend(false);
    }
  };

  const handleChatSubmit = (e: React.FormEvent) => {
    e.preventDefault();
    const trimmed = chatInput.trim();
    if (!trimmed) return;
    onSendChat(activeChannel, trimmed);
    setChatInput('');
  };

  return (
    <aside className={`kw-sidebar ${open ? 'open' : ''}`} aria-label="Social & Live Chat">
      {/* Friends Header */}
      <div className="kw-sidebar-section-head">
        <span className="kw-sidebar-title">
          <Users size={14} color="var(--cyan)" /> SOCIAL
        </span>
        <span className="kw-badge-count">
          {Math.max(1, onlinePlayers.length)} ONLINE
        </span>
      </div>

      {/* Add Friend Input */}
      <form className="kw-friend-add-form" onSubmit={handleFriendSubmit}>
        <input
          className="kw-input"
          type="text"
          placeholder="Add friend by name..."
          value={friendInput}
          onChange={(e) => setFriendInput(e.target.value)}
          disabled={addingFriend}
          maxLength={24}
        />
        <button
          type="submit"
          className="kw-btn kw-btn-primary kw-btn-sm"
          style={{ height: 34, padding: '0 10px' }}
          disabled={addingFriend || !friendInput.trim()}
          title="Add Friend"
        >
          <UserPlus size={14} />
        </button>
      </form>

      {/* Friends & Online Roster List */}
      <div className="kw-friends-list">
        <div className="kw-friend-group-label">
          FRIENDS ({onlineFriendCount}/{friendEntries.length})
        </div>

        {friendEntries.length === 0 ? (
          <div style={{ padding: '8px 8px 12px', fontSize: 11.5, color: 'var(--text-muted)', lineHeight: 1.45 }}>
            No friends added yet. Enter a Summoner Name above to track their live match status.
          </div>
        ) : (
          friendEntries.map((f) => (
            <div key={f.username} className="kw-friend-row">
              <div className="kw-presence-ring">
                {f.username.slice(0, 2).toUpperCase()}
                <span className={`kw-presence-dot ${f.status}`} />
              </div>
              <div className="kw-friend-info">
                <div className="kw-friend-name">{f.username}</div>
                <div className={`kw-friend-status ${f.status}`}>
                  <span>{STATUS_LABELS[f.status]}</span>
                  {f.rank && <span style={{ color: 'var(--gold)' }}>· {f.rank}</span>}
                </div>
              </div>
            </div>
          ))
        )}

        {otherOnlinePlayers.length > 0 && (
          <>
            <div className="kw-friend-group-label" style={{ marginTop: 8 }}>
              ARENA LOBBY ({otherOnlinePlayers.length})
            </div>
            {otherOnlinePlayers.map((p) => (
              <div key={p.playerId} className="kw-friend-row">
                <div className="kw-presence-ring">
                  {p.username.slice(0, 2).toUpperCase()}
                  <span className={`kw-presence-dot ${p.status}`} />
                </div>
                <div className="kw-friend-info">
                  <div className="kw-friend-name">{p.username}</div>
                  <div className={`kw-friend-status ${p.status}`}>
                    <span>{STATUS_LABELS[p.status]}</span>
                    {p.rank && <span style={{ color: 'var(--text-muted)' }}>· {p.rank}</span>}
                  </div>
                </div>
                <button
                  type="button"
                  className="kw-icon-btn"
                  style={{ width: 26, height: 26 }}
                  title={`Add ${p.username}`}
                  onClick={() => onAddFriend(p.username)}
                >
                  <UserPlus size={12} />
                </button>
              </div>
            ))}
          </>
        )}
      </div>

      {/* Live WebSocket Chat Panel */}
      <div className="kw-chat-panel">
        <div className="kw-sidebar-section-head" style={{ padding: '8px 12px' }}>
          <span className="kw-sidebar-title">
            <MessageSquare size={13} color="var(--cyan)" /> LIVE CHAT
          </span>
          <span
            style={{
              fontFamily: 'var(--font-mono)',
              fontSize: 10,
              color: wsConnected ? '#34d399' : '#fb7185',
            }}
          >
            {wsConnected ? 'WS LIVE' : 'RECONNECTING'}
          </span>
        </div>

        <div className="kw-chat-tabs">
          <button
            type="button"
            className={`kw-chat-tab ${chatTab === 'global' ? 'active' : ''}`}
            onClick={() => setChatTab('global')}
          >
            Global
          </button>
          <button
            type="button"
            className={`kw-chat-tab ${chatTab === 'lobby' ? 'active' : ''}`}
            onClick={() => setChatTab('lobby')}
          >
            Lobby
          </button>
          <button
            type="button"
            className={`kw-chat-tab ${chatTab === 'match' ? 'active' : ''}`}
            onClick={() => setChatTab('match')}
            disabled={!activeMatchId}
            style={{ opacity: activeMatchId ? 1 : 0.4 }}
          >
            Match
          </button>
        </div>

        <div className="kw-chat-messages">
          {visibleMessages.length === 0 ? (
            <div style={{ fontSize: 11.5, color: 'var(--text-muted)', padding: '6px 2px' }}>
              Connected to #{chatTab}. Say hello to other Kachi Wars fighters!
            </div>
          ) : (
            visibleMessages.map((m) => (
              <div key={m.id} className={`kw-chat-msg ${m.system ? 'system' : ''}`}>
                {!m.system && <span className="kw-chat-time">{formatTime(m.timestamp)}</span>}
                {!m.system && (
                  <span
                    className={`kw-chat-sender ${
                      m.sender.toLowerCase() === user.username.toLowerCase() ? 'me' : ''
                    }`}
                  >
                    {m.sender}:
                  </span>
                )}
                <span>{m.text}</span>
              </div>
            ))
          )}
          <div ref={messagesEndRef} />
        </div>

        <form className="kw-chat-input-bar" onSubmit={handleChatSubmit}>
          <input
            className="kw-input"
            type="text"
            placeholder={`Message #${chatTab}...`}
            value={chatInput}
            onChange={(e) => setChatInput(e.target.value)}
            maxLength={240}
          />
          <button
            type="submit"
            className="kw-btn kw-btn-primary kw-btn-sm"
            style={{ height: 34, padding: '0 10px' }}
            disabled={!chatInput.trim()}
            aria-label="Send message"
          >
            <Send size={13} />
          </button>
        </form>
      </div>
    </aside>
  );
};
