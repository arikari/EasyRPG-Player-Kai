// Embed this file once in a project's online bootstrap. It also runs on
// pre-session Kai builds. Adapters own all game IDs, codecs and win rules.
globalThis.KaiSession = adapter => {
    const encode = value => JSON.stringify(value);
    const read = start => {
        if (!start) return;
        if (start.session == null) return adapter.legacy(start);
        let packet;
        try { packet = JSON.parse(start.session); } catch { return; }
        if (packet?.version !== 2 || packet.game !== adapter.id) return;
        const data = packet.initialState;
        if (!adapter.valid(data)) return;
        // A mixed room must be playable from either representation.
        if (adapter.projected(start) && encode(adapter.legacy(start)) !== encode(data)) return;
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
        if (!observed || !terminal || terminal.length !== 3 ||
            !terminal.every((n, i) => n === observed[i])) return false;
        if (!data.outcome) return true;
        const result = adapter.result(observed);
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
        playable: data => data.version === 1 && data.frames?.length === data.terminal?.[0] + 1 && !!read(data.start),
        get nativeTerrain() { return typeof rm2k3.netplayState === 'function'; },
        save: data => rm2k3.netplayState(encode(data)),
        load: () => JSON.parse(rm2k3.netplayState() || 'null'),
    };
};
