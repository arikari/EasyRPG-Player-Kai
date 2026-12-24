// Embed this file once in a project's online bootstrap. It also runs on
// pre-session Kai builds. Adapters own all game IDs, codecs and win rules.
// SDK 2.1.0. Undefined alone indicates failure when decoding state.
globalThis.KaiSession = adapter => {
    const encode = value => JSON.stringify(value);
    const read = start => {
        if (!start) return;
        if (start.session === undefined) return adapter.legacy?.(start);
        let packet;
        try { packet = JSON.parse(start.session); } catch { return; }
        if (packet?.version !== 2 || packet.game !== adapter.id) return;
        const data = packet.initialState;
        if (!adapter.valid(data)) return;
        // A mixed room must be playable from either representation.
        if (adapter.projected?.(start) && encode(adapter.legacy(start)) !== encode(data)) return;
        return data;
    };
    function begin(initialState) {
        rm2k3.netplayState?.('');
        rm2k3.netplaySession?.(encode({version: 2, game: adapter.id, initialState}));
    }
    function finish(result) {
        const winner = adapter.winner(result);
        rm2k3.netplayOutcome?.(encode({version: 2, winner, result}));
    }
    function matches(data, observed) {
        const terminal = data.terminal;
        if (!observed || !Array.isArray(terminal) || terminal.length !== 3) return false;
        const projected = Array.isArray(observed);
        if (projected) {
            if (!terminal.every((n, i) => n === observed[i])) return false;
            if (!data.outcome) return true;
        } else if (terminal[0] !== observed.frame || !data.outcome) return false;
        const result = projected ? adapter.result(observed) : observed.result;
        return data.outcome === encode({version: 2, winner: adapter.winner(result), result});
    }
    function append(feed, batch) {
        if (!feed || batch.match !== feed.match) return;
        if (batch.frames) for (const frame of batch.frames) feed.frames.push(frame);
        if (batch.terminal) {
            feed.terminal = batch.terminal;
            feed.outcome = batch.outcome;
        }
    }
    return {
        read, begin, finish, matches, append,
        watch: command => command ? rm2k3.netplayWatch?.(command) : rm2k3.netplayWatch?.(),
        request: (operation, input = {}) => rm2k3.requestHost?.('netplay.replays', {operation, ...input}) ?? 0,
        playable: data => data?.version === 1 && Array.isArray(data.terminal) && data.terminal.length === 3 &&
            Array.isArray(data.frames) && data.frames.length === data.terminal[0] + 1 && read(data.start) !== undefined,
        get nativeTerrain() { return typeof rm2k3.netplayState === 'function'; },
        save: data => rm2k3.netplayState(encode(data)),
        load: () => JSON.parse(rm2k3.netplayState() || 'null'),
    };
};
