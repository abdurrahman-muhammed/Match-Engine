const net = require("net");
const WebSocket = require("ws");

const TCP_PORT = 5000;
const WS_PORT  = 8080;   

const wss = new WebSocket.Server({ port: WS_PORT });
console.log("WebSocket server listening on ws://localhost:" + WS_PORT);

const tcp = net.createConnection({ host: "127.0.0.1", port: TCP_PORT }, () => {
    console.log("Connected to matching engine");
    tcp.write("SUB\n");   
});

tcp.on("data", (data) => {
    const lines = data.toString().split("\n").filter(x => x.trim() !== "");

    for (const line of lines) {
        for (const ws of wss.clients) {
            if (ws.readyState === WebSocket.OPEN) {
                ws.send(line);
            }
        }
    }
});

tcp.on("error", (err) => {
    console.error("TCP error:", err);
});
