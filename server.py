import os
import subprocess
from mcp.server.mcpserver import MCPServer

mcp = MCPServer("LambdacoreTest")

@mcp.tool()
def sistem_durumu() -> str:
    """Sistemin çalışma süresini (uptime) ve bellek durumunu döndürür."""
    uptime = subprocess.getoutput("uptime -p")
    mem = subprocess.getoutput("free -h | awk '/^Mem:/ {print $3 \"/\" $2}'")
    return f"Uptime: {uptime} | RAM Kullanımı: {mem}"

@mcp.tool()
def dizin_listele(yol: str = ".") -> list[str]:
    """Belirtilen dizindeki dosya ve klasörleri listeler."""
    return os.listdir(yol)

if __name__ == "__main__":
    mcp.run(transport="streamable-http", host="127.0.0.1", port=443)
