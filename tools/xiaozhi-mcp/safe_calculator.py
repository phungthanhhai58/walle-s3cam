import logging

from mcp.server.fastmcp import FastMCP

logging.basicConfig(level=logging.INFO)

mcp = FastMCP("WallE-MCP-Connection-Test")


@mcp.tool()
def add_numbers(a: int, b: int) -> dict:
    """Add two integers exactly to verify the XiaoZhi MCP connection."""
    if not (-1_000_000 <= a <= 1_000_000):
        raise ValueError("a must be between -1000000 and 1000000")
    if not (-1_000_000 <= b <= 1_000_000):
        raise ValueError("b must be between -1000000 and 1000000")
    return {"sum": a + b}


if __name__ == "__main__":
    mcp.run(transport="stdio")
