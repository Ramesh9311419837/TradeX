
"use client";

import {
  useCallback,
  useEffect,
  useMemo,
  useState,
} from "react";
import type { FormEvent } from "react";
import { useRouter } from "next/navigation";

type Stock = {
  stockId: number;
  symbol: string;
  companyName: string;
  currentPrice: string;
};

type Wallet = {
  userId: number;
  balance: string;
  reservedBalance: string;
  availableBalance: string;
};

type Holding = {
  stockId: number;
  symbol: string;
  companyName: string;
  quantity: number;
  reservedQuantity: number;
  availableQuantity: number;
  averagePrice: string;
};

type TradingOrder = {
  orderId: number;
  stockId: number;
  side: "BUY" | "SELL";
  type: string;
  limitPrice: string;
  quantity: number;
  remainingQuantity: number;
  status: string;
  createdAt: string;
};

type Trade = {
  tradeId: number;
  symbol: string;
  side: "BUY" | "SELL";
  quantity: number;
  executionPrice: string;
  executedAt: string;
  counterpartyUserId: number;
};

type BookOrder = {
  orderId: number;
  price: string;
  remainingQuantity: number;
  createdAt: string;
};

type WalletTransaction = {
  transactionId: number;
  type: "DEPOSIT" | "WITHDRAWAL" | "BUY" | "SELL";
  amount: string;
  referenceId: string;
  createdAt: string;
};

type ApiData<T> = {
  success: boolean;
  error?: string;
  message?: string;
  code?: string;
} & T;

type DialogState = {
  title: string;
  message: string;
  action?: "deposit";
};

type WalletMode = "deposit" | "withdraw";

const money = (value: string | number) =>
  new Intl.NumberFormat("en-IN", {
    style: "currency",
    currency: "INR",
    maximumFractionDigits: 2,
  }).format(Number(value) || 0);

async function api<T>(
  path: string,
  options?: RequestInit
): Promise<T> {
  const response = await fetch(`/api/tradex/${path}`, {
    cache: "no-store",
    ...options,
  });

  const data = await response.json();

  if (!response.ok || data.success === false) {
    const error = new Error(
      data.error || data.message || "Request failed."
    ) as Error & {
      status?: number;
      code?: string;
    };

    error.status = response.status;
    error.code = data.code;

    throw error;
  }

  return data as T;
}

export default function Home() {
  const router = useRouter();

  const [userId, setUserId] = useState<number | null>(null);
  const [userName, setUserName] = useState("TradeX Trader");
  const [userEmail, setUserEmail] = useState("");

  const [sessionLoading, setSessionLoading] = useState(true);

  const [wallet, setWallet] = useState<Wallet | null>(null);
  const [stocks, setStocks] = useState<Stock[]>([]);
  const [holdings, setHoldings] = useState<Holding[]>([]);
  const [orders, setOrders] = useState<TradingOrder[]>([]);
  const [trades, setTrades] = useState<Trade[]>([]);
  const [bids, setBids] = useState<BookOrder[]>([]);
  const [asks, setAsks] = useState<BookOrder[]>([]);
  const [transactions, setTransactions] = useState<WalletTransaction[]>([]);

  const [stockId, setStockId] = useState(1);
  const [side, setSide] = useState<"BUY" | "SELL">("BUY");
  const [quantity, setQuantity] = useState("1");
  const [price, setPrice] = useState("3500");

  const [loading, setLoading] = useState(true);
  const [submitting, setSubmitting] = useState(false);
  const [loggingOut, setLoggingOut] = useState(false);
  const [walletSubmitting, setWalletSubmitting] = useState(false);

  const [message, setMessage] = useState("");
  const [error, setError] = useState("");

  const [dialog, setDialog] = useState<DialogState | null>(null);
  const [walletMode, setWalletMode] = useState<WalletMode | null>(null);
  const [walletAmount, setWalletAmount] = useState("1000");

  const selectedStock = stocks.find(
    (stock) => stock.stockId === stockId
  );

  const selectedHolding = holdings.find(
    (holding) => holding.stockId === stockId
  );

  // -------------------------------------------------------
  // SESSION
  // -------------------------------------------------------

  useEffect(() => {
    let cancelled = false;

    async function loadSession() {
      try {
        const response = await fetch(
          "/api/tradex/auth/session",
          { cache: "no-store" }
        );

        if (!response.ok) {
          router.replace("/login");
          return;
        }

        const session = await response.json();

        if (
          !session.success ||
          !Number.isInteger(session.userId)
        ) {
          router.replace("/login");
          return;
        }

        if (!cancelled) {
          setUserId(session.userId);

          setUserName(
            typeof session.name === "string" &&
            session.name.trim()
              ? session.name
              : "TradeX Trader"
          );

          setUserEmail(
            typeof session.email === "string"
              ? session.email
              : ""
          );
        }
      } catch {
        if (!cancelled) {
          setError("Could not verify your session.");
          router.replace("/login");
        }
      } finally {
        if (!cancelled) {
          setSessionLoading(false);
        }
      }
    }

    loadSession();

    return () => {
      cancelled = true;
    };
  }, [router]);


  // -------------------------------------------------------
  // LOAD DASHBOARD DATA
  // -------------------------------------------------------

  const refresh = useCallback(async () => {
    if (userId === null) return;

    try {
      const id = userId;

      const [
        walletData,
        stockData,
        portfolioData,
        orderData,
        tradeData,
        bookData,
        transactionData,
      ] = await Promise.all([
        api<ApiData<Wallet>>(`wallet/${id}`),

        api<ApiData<{ stocks: Stock[] }>>("stocks"),

        api<ApiData<{ holdings: Holding[] }>>(
          `portfolio/${id}`
        ),

        api<ApiData<{ orders: TradingOrder[] }>>(
          `orders/${id}`
        ),

        api<ApiData<{ trades: Trade[] }>>(
          `trades/${id}`
        ),

        api<ApiData<{
          bids: BookOrder[];
          asks: BookOrder[];
        }>>(`orderbook/${stockId}`),

        api<ApiData<{
          transactions: WalletTransaction[];
        }>>(`transactions/${id}`),
      ]);

      setWallet(walletData);
      setStocks(stockData.stocks);
      setHoldings(portfolioData.holdings);
      setOrders(orderData.orders);
      setTrades(tradeData.trades);
      setBids(bookData.bids);
      setAsks(bookData.asks);
      setTransactions(transactionData.transactions);

      setError("");
    } catch (err) {
      const apiError = err as Error & { status?: number };

      setError(
        err instanceof Error
          ? err.message
          : "Could not load dashboard."
      );

      if (apiError.status === 401) {
        router.replace("/login");
      }
    } finally {
      setLoading(false);
    }
  }, [userId, stockId, router]);

  useEffect(() => {
    if (userId === null) return;

    void refresh();

    const timer = window.setInterval(
      () => void refresh(),
      12000
    );

    return () => window.clearInterval(timer);
  }, [refresh, userId]);


  // -------------------------------------------------------
  // CALCULATED DASHBOARD VALUES
  // -------------------------------------------------------

  const portfolioValue = useMemo(() => {
    return holdings.reduce((total, holding) => {
      const stock = stocks.find(
        (item) => item.stockId === holding.stockId
      );

      return total +
        Number(stock?.currentPrice || 0) * holding.quantity;
    }, 0);
  }, [holdings, stocks]);

  const totalShares = holdings.reduce(
    (sum, holding) => sum + holding.quantity,
    0
  );

  const activeOrders = orders.filter(
    (order) =>
      order.status === "PENDING" ||
      order.status === "PARTIALLY_FILLED"
  );


  // -------------------------------------------------------
  // STOCK SELECTION
  // -------------------------------------------------------

  function selectStock(stock: Stock) {
    setStockId(stock.stockId);
    setPrice(Number(stock.currentPrice).toFixed(2));
    setMessage("");
    setError("");
  }


  // -------------------------------------------------------
  // INSUFFICIENT BALANCE / SHARES DIALOGS
  // -------------------------------------------------------

  function showInsufficientBalance(
    required: number,
    available: number
  ) {
    setDialog({
      title: "Insufficient balance",
      message:
        `This BUY order requires ${money(required)}, ` +
        `but your available balance is only ${money(available)}. ` +
        "Add virtual funds or reduce your order quantity.",
      action: "deposit",
    });
  }

  function showInsufficientShares(
    requested: number,
    available: number,
    symbol: string
  ) {
    setDialog({
      title: "Insufficient shares",
      message:
        `You requested to sell ${requested} ${symbol} shares, ` +
        `but only ${available} shares are currently available. ` +
        "Reduce the quantity or wait for other BUY orders to complete.",
    });
  }


  // -------------------------------------------------------
  // PLACE BUY / SELL ORDER
  // -------------------------------------------------------

  async function placeOrder(
    event: FormEvent<HTMLFormElement>
  ) {
    event.preventDefault();

    setMessage("");
    setError("");
    setDialog(null);

    const qty = Number(quantity);
    const limitPrice = Number(price);

    if (!Number.isInteger(qty) || qty <= 0) {
      setError("Quantity must be a positive whole number.");
      return;
    }

    if (!Number.isFinite(limitPrice) || limitPrice <= 0) {
      setError("Enter a valid limit price.");
      return;
    }

    if (userId === null || !wallet) {
      setError("Your account is not ready. Please sign in again.");
      return;
    }

    const estimatedValue = qty * limitPrice;

    // Friendly client-side checks.
    // The C++ backend still performs the authoritative checks.

    if (
      side === "BUY" &&
      estimatedValue > Number(wallet.availableBalance)
    ) {
      showInsufficientBalance(
        estimatedValue,
        Number(wallet.availableBalance)
      );
      return;
    }

    if (side === "SELL") {
      const availableShares =
        selectedHolding?.availableQuantity || 0;

      if (qty > availableShares) {
        showInsufficientShares(
          qty,
          availableShares,
          selectedStock?.symbol || "selected stock"
        );
        return;
      }
    }

    setSubmitting(true);

    try {
      const result = await api<ApiData<{
        orderId: number;
        status: string;
        remainingQuantity: number;
        trades: unknown[];
      }>>("orders", {
        method: "POST",
        headers: {
          "Content-Type": "application/json",
        },
        body: JSON.stringify({
          userId,
          stockId,
          side,
          type: "LIMIT",
          quantity: qty,
          limitPricePaise: Math.round(limitPrice * 100),
        }),
      });

      setMessage(
        `Order #${result.orderId} submitted. ` +
        `Status: ${result.status}. ` +
        `Executed trades: ${result.trades.length}.`
      );

      setQuantity("1");

      await refresh();
    } catch (err) {
      const apiError = err as Error & {
        status?: number;
        code?: string;
      };

      const errorMessage =
        apiError.message || "Order failed.";

      if (
        apiError.code === "INSUFFICIENT_BALANCE" ||
        errorMessage.toLowerCase().includes(
          "insufficient available buyer balance"
        )
      ) {
        showInsufficientBalance(
          qty * limitPrice,
          Number(wallet.availableBalance)
        );
      }
      else if (
        apiError.code === "INSUFFICIENT_SHARES" ||
        errorMessage.toLowerCase().includes(
          "insufficient available shares"
        )
      ) {
        showInsufficientShares(
          qty,
          selectedHolding?.availableQuantity || 0,
          selectedStock?.symbol || "selected stock"
        );
      }
      else {
        setError(errorMessage);
      }

      if (apiError.status === 401) {
        router.replace("/login");
      }

      await refresh();
    } finally {
      setSubmitting(false);
    }
  }


  // -------------------------------------------------------
  // CANCEL ORDER
  // -------------------------------------------------------

  async function cancelOrder(orderId: number) {
    setMessage("");
    setError("");

    try {
      const result = await api<ApiData<{
        message: string;
      }>>(`orders/${orderId}/cancel`, {
        method: "POST",
      });

      setMessage(result.message);
      await refresh();
    } catch (err) {
      setError(
        err instanceof Error
          ? err.message
          : "Cancellation failed."
      );
    }
  }


  // -------------------------------------------------------
  // OPEN VIRTUAL WALLET DIALOG
  // -------------------------------------------------------

  function openWalletDialog(mode: WalletMode) {
    setWalletMode(mode);
    setWalletAmount("1000");
    setError("");
    setMessage("");
    setDialog(null);
  }


  // -------------------------------------------------------
  // ADD / WITHDRAW VIRTUAL FUNDS
  // -------------------------------------------------------

  async function submitWalletOperation(
    event: FormEvent<HTMLFormElement>
  ) {
    event.preventDefault();

    if (!walletMode || !wallet || userId === null) {
      return;
    }

    const amount = Number(walletAmount);

    if (
      !Number.isFinite(amount) ||
      amount < 1 ||
      amount > 100000
    ) {
      setError(
        "Enter an amount between ₹1 and ₹1,00,000."
      );
      return;
    }

    if (
      walletMode === "withdraw" &&
      amount > Number(wallet.availableBalance)
    ) {
      setError(
        `Insufficient available balance. ` +
        `You can withdraw up to ${money(wallet.availableBalance)}.`
      );
      return;
    }

    const amountPaise = Math.round(amount * 100);

    setWalletSubmitting(true);
    setError("");

    try {
      const endpoint =
        walletMode === "deposit"
          ? "wallet/deposit"
          : "wallet/withdraw";

      const result = await api<ApiData<{
        transactionId: number;
        message: string;
      }>>(endpoint, {
        method: "POST",
        headers: {
          "Content-Type": "application/json",
        },
        body: JSON.stringify({
          amountPaise,
        }),
      });

      setWalletMode(null);

      setMessage(
        `${result.message} Transaction #${result.transactionId}.`
      );

      await refresh();
    } catch (err) {
      const apiError = err as Error & { status?: number };

      setError(
        apiError.message || "Wallet operation failed."
      );

      if (apiError.status === 401) {
        router.replace("/login");
      }
    } finally {
      setWalletSubmitting(false);
    }
  }


  // -------------------------------------------------------
  // LOGOUT
  // -------------------------------------------------------

  async function logout() {
    setLoggingOut(true);

    try {
      await fetch("/api/tradex/auth/logout", {
        method: "POST",
        cache: "no-store",
      });
    } finally {
      router.replace("/login");
      router.refresh();
    }
  }


  // -------------------------------------------------------
  // SESSION LOADING
  // -------------------------------------------------------

  if (sessionLoading || userId === null) {
    return (
      <main
        className="app-shell"
        style={{
          minHeight: "100vh",
          display: "grid",
          placeItems: "center",
        }}
      >
        <div>Verifying your TradeX session...</div>
      </main>
    );
  }


  // -------------------------------------------------------
  // MAIN DASHBOARD
  // -------------------------------------------------------

  return (
    <main className="app-shell">
      <aside className="sidebar">
        <div className="brand">
          <div className="brand-icon">T</div>

          <div>
            <h2>TradeX</h2>
            <span>SIMULATED EXCHANGE</span>
          </div>
        </div>

        <p className="section-label">WORKSPACE</p>

        <nav className="sidebar-nav">
          <a className="nav-item active" href="#overview">▦ Overview</a>
          <a className="nav-item" href="#wallet">₹ Wallet</a>
          <a className="nav-item" href="#market">◈ Markets</a>
          <a className="nav-item" href="#portfolio">▤ Portfolio</a>
          <a className="nav-item" href="#orders">↕ Orders</a>
          <a className="nav-item" href="#trades">◷ Trade history</a>
          <a className="nav-item" href="#transactions">₹ Transactions</a>
        </nav>

        <div className="sidebar-bottom">
          <div className="demo-card">
            <span className="status-dot" />

            <div>
              <strong>Paper trading mode</strong>
              <small>Virtual funds only</small>
            </div>
          </div>

          <small className="sidebar-footer">
            C++17 · Crow · MySQL · Next.js
          </small>
        </div>
      </aside>

      <section className="main-area">
        <header className="topbar">
          <div>
            <small>Workspace / Overview</small>
            <h2>Trading Dashboard</h2>
          </div>

          <div className="topbar-right">
            <span className="connection-pill">
              <span className="status-dot" />
              API connected
            </span>

            <div
              style={{
                display: "flex",
                flexDirection: "column",
                alignItems: "flex-end",
                gap: 3,
                minWidth: 130,
              }}
            >
              <strong style={{ fontSize: 14 }}>
                {userName}
              </strong>

              <small style={{ fontSize: 11, color: "#8792a5" }}>
                Account #{userId}
              </small>
            </div>

            <button
              className="refresh-button"
              onClick={logout}
              disabled={loggingOut}
              type="button"
            >
              {loggingOut ? "Logging out..." : "Log out"}
            </button>
          </div>
        </header>

        <div className="dashboard-content" id="overview">
          <div className="welcome-row">
            <div>
              <span className="eyebrow">MARKET OVERVIEW</span>
              <h1>Welcome, {userName}.</h1>
              <p>
                Monitor your portfolio and execute orders through
                the TradeX matching engine.
              </p>
            </div>

            <button
              className="refresh-button"
              onClick={() => void refresh()}
              disabled={loading}
            >
              ↻ Refresh
            </button>
          </div>

          {error && (
            <div className="alert error-alert" role="alert">
              <strong>Error</strong>
              <span>{error}</span>
            </div>
          )}

          {message && (
            <div className="alert success-alert" role="status">
              <strong>Success</strong>
              <span>{message}</span>
            </div>
          )}


          {/* WALLET */}

          <section id="wallet" className="wallet-section">
            <div className="section-heading">
              <div>
                <span className="eyebrow">ACCOUNT SUMMARY</span>
                <h2>My wallet</h2>
                <p>
                  Manage your virtual trading funds.
                </p>
              </div>

              <span className="wallet-user">
                {userName}
              </span>
            </div>

            <div className="stats-grid wallet-grid">
              <div className="stat-card wallet-total">
                <span>Total wallet balance</span>

                <strong>
                  {wallet ? money(wallet.balance) : "—"}
                </strong>

                <small>Complete account balance</small>
              </div>

              <div className="stat-card wallet-available">
                <span>Available balance</span>

                <strong>
                  {wallet ? money(wallet.availableBalance) : "—"}
                </strong>

                <small>Available for withdrawal and BUY orders</small>
              </div>

              <div className="stat-card wallet-reserved">
                <span>Reserved balance</span>

                <strong>
                  {wallet ? money(wallet.reservedBalance) : "—"}
                </strong>

                <small>Funds locked in active BUY orders</small>
              </div>
            </div>

            <div
              style={{
                display: "flex",
                gap: 12,
                flexWrap: "wrap",
                marginTop: 18,
              }}
            >
              <button
                className="submit-buy"
                type="button"
                onClick={() => openWalletDialog("deposit")}
              >
                + Add virtual funds
              </button>

              <button
                className="refresh-button"
                type="button"
                onClick={() => openWalletDialog("withdraw")}
              >
                Withdraw virtual funds
              </button>
            </div>

            <p
              style={{
                fontSize: 11,
                color: "#8995a8",
                marginTop: 12,
              }}
            >
              Demo wallet only. These funds are simulated and cannot
              be transferred to a bank or UPI app.
            </p>
          </section>


          {/* SUMMARY CARDS */}

          <div className="stats-grid">
            <Stat
              label="Portfolio market value"
              value={money(portfolioValue)}
              subtitle="Based on current stock prices"
            />

            <Stat
              label="Total shares held"
              value={totalShares.toString()}
              subtitle={`${holdings.length} stock positions`}
            />

            <Stat
              label="Active orders"
              value={activeOrders.length.toString()}
              subtitle="Pending and partially filled"
            />

            <Stat
              label="Trade executions"
              value={trades.length.toString()}
              subtitle="Recorded transactions"
            />
          </div>


          {/* MARKET AND ORDER TICKET */}

          <div className="primary-grid">
            <section className="panel" id="market">
              <PanelHeader
                title="Market watch"
                subtitle="Select a stock to view and trade."
              />

              <div className="table-scroll">
                <table className="data-table">
                  <thead>
                    <tr>
                      <th>STOCK</th>
                      <th>PRICE</th>
                      <th>ACTION</th>
                    </tr>
                  </thead>

                  <tbody>
                    {stocks.map((stock) => (
                      <tr
                        key={stock.stockId}
                        className={
                          stockId === stock.stockId
                            ? "selected-row"
                            : ""
                        }
                      >
                        <td>
                          <strong>{stock.symbol}</strong>

                          <small className="company-name">
                            {stock.companyName}
                          </small>
                        </td>

                        <td>{money(stock.currentPrice)}</td>

                        <td>
                          <button
                            className="small-button"
                            onClick={() => selectStock(stock)}
                          >
                            {stockId === stock.stockId
                              ? "Selected"
                              : "Trade"}
                          </button>
                        </td>
                      </tr>
                    ))}

                    {stocks.length === 0 && (
                      <tr>
                        <td colSpan={3} className="empty-state">
                          No stocks found.
                        </td>
                      </tr>
                    )}
                  </tbody>
                </table>
              </div>
            </section>


            <section className="panel order-ticket">
              <PanelHeader
                title="Place an order"
                subtitle="Submit a limit order to the exchange."
              />

              <div className="selected-stock">
                <div>
                  <small>SELECTED STOCK</small>
                  <strong>
                    {selectedStock?.symbol || "Loading..."}
                  </strong>
                </div>

                <div>
                  <small>MARKET PRICE</small>
                  <strong>
                    {selectedStock
                      ? money(selectedStock.currentPrice)
                      : "—"}
                  </strong>
                </div>
              </div>

              <div className="side-toggle">
                <button
                  className={side === "BUY" ? "buy-active" : ""}
                  onClick={() => setSide("BUY")}
                  type="button"
                >
                  BUY
                </button>

                <button
                  className={side === "SELL" ? "sell-active" : ""}
                  onClick={() => setSide("SELL")}
                  type="button"
                >
                  SELL
                </button>
              </div>

              <form className="order-form" onSubmit={placeOrder}>
                <label>
                  Quantity

                  <input
                    type="number"
                    min="1"
                    step="1"
                    value={quantity}
                    onChange={(event) =>
                      setQuantity(event.target.value)
                    }
                    required
                  />
                </label>

                <label>
                  Limit price (₹)

                  <input
                    type="number"
                    min="0.01"
                    step="0.01"
                    value={price}
                    onChange={(event) =>
                      setPrice(event.target.value)
                    }
                    required
                  />
                </label>

                <div className="estimate">
                  <span>Estimated order value</span>

                  <strong>
                    {money(
                      Number(quantity || 0) *
                      Number(price || 0)
                    )}
                  </strong>
                </div>

                {side === "BUY" && wallet && (
                  <small style={{ color: "#8795a7" }}>
                    Available funds: {money(wallet.availableBalance)}
                  </small>
                )}

                {side === "SELL" && selectedHolding && (
                  <small style={{ color: "#8795a7" }}>
                    Available shares: {selectedHolding.availableQuantity}
                  </small>
                )}

                <button
                  className={
                    side === "BUY"
                      ? "submit-buy"
                      : "submit-sell"
                  }
                  type="submit"
                  disabled={submitting || !selectedStock}
                >
                  {submitting
                    ? "Processing..."
                    : `${side} ${selectedStock?.symbol || "STOCK"}`}
                </button>

                <small className="disclaimer">
                  Limit orders only · Simulated trading
                </small>
              </form>
            </section>
          </div>


          {/* PORTFOLIO AND ORDER BOOK */}

          <div className="secondary-grid">
            <section className="panel" id="portfolio">
              <PanelHeader
                title="Your portfolio"
                subtitle="Holdings and available shares."
              />

              <div className="table-scroll">
                <table className="data-table">
                  <thead>
                    <tr>
                      <th>STOCK</th>
                      <th>QUANTITY</th>
                      <th>AVAILABLE</th>
                      <th>AVG. PRICE</th>
                    </tr>
                  </thead>

                  <tbody>
                    {holdings.map((holding) => (
                      <tr key={holding.stockId}>
                        <td>
                          <strong>{holding.symbol}</strong>
                        </td>

                        <td>{holding.quantity}</td>

                        <td className="buy-text">
                          {holding.availableQuantity}
                        </td>

                        <td>{money(holding.averagePrice)}</td>
                      </tr>
                    ))}

                    {holdings.length === 0 && (
                      <tr>
                        <td colSpan={4} className="empty-state">
                          No holdings found.
                        </td>
                      </tr>
                    )}
                  </tbody>
                </table>
              </div>
            </section>


            <section className="panel">
              <PanelHeader
                title="Order book"
                subtitle={`${selectedStock?.symbol || "Selected stock"} · Active orders`}
              />

              <div className="book-grid">
                <div>
                  <strong className="buy-text">BUY ORDERS</strong>

                  {bids.slice(0, 6).map((bid) => (
                    <div className="book-row" key={bid.orderId}>
                      <span>{money(bid.price)}</span>
                      <strong>{bid.remainingQuantity}</strong>
                    </div>
                  ))}

                  {bids.length === 0 && (
                    <p className="empty-state">No active bids</p>
                  )}
                </div>

                <div>
                  <strong className="sell-text">SELL ORDERS</strong>

                  {asks.slice(0, 6).map((ask) => (
                    <div className="book-row" key={ask.orderId}>
                      <span>{money(ask.price)}</span>
                      <strong>{ask.remainingQuantity}</strong>
                    </div>
                  ))}

                  {asks.length === 0 && (
                    <p className="empty-state">No active asks</p>
                  )}
                </div>
              </div>
            </section>
          </div>


          {/* RECENT ORDERS */}

          <section className="panel" id="orders">
            <PanelHeader
              title="Recent orders"
              subtitle="Pending, filled and cancelled orders."
            />

            <div className="table-scroll">
              <table className="data-table">
                <thead>
                  <tr>
                    <th>ORDER ID</th>
                    <th>STOCK</th>
                    <th>SIDE</th>
                    <th>LIMIT PRICE</th>
                    <th>QTY</th>
                    <th>REMAINING</th>
                    <th>STATUS</th>
                    <th>ACTION</th>
                  </tr>
                </thead>

                <tbody>
                  {orders.slice(0, 10).map((order) => {
                    const stock = stocks.find(
                      (item) => item.stockId === order.stockId
                    );

                    const active =
                      order.status === "PENDING" ||
                      order.status === "PARTIALLY_FILLED";

                    return (
                      <tr key={order.orderId}>
                        <td>#{order.orderId}</td>

                        <td>
                          {stock?.symbol || `Stock ${order.stockId}`}
                        </td>

                        <td
                          className={
                            order.side === "BUY"
                              ? "buy-text"
                              : "sell-text"
                          }
                        >
                          {order.side}
                        </td>

                        <td>{money(order.limitPrice)}</td>
                        <td>{order.quantity}</td>
                        <td>{order.remainingQuantity}</td>

                        <td>
                          <span
                            className={`status-badge ${order.status.toLowerCase()}`}
                          >
                            {order.status}
                          </span>
                        </td>

                        <td>
                          {active ? (
                            <button
                              className="cancel-button"
                              onClick={() =>
                                cancelOrder(order.orderId)
                              }
                            >
                              Cancel
                            </button>
                          ) : "—"}
                        </td>
                      </tr>
                    );
                  })}

                  {orders.length === 0 && (
                    <tr>
                      <td colSpan={8} className="empty-state">
                        No orders found.
                      </td>
                    </tr>
                  )}
                </tbody>
              </table>
            </div>
          </section>


          {/* TRADE HISTORY */}

          <section className="panel" id="trades">
            <PanelHeader
              title="Trade history"
              subtitle="Executed trades for this account."
            />

            <div className="table-scroll">
              <table className="data-table">
                <thead>
                  <tr>
                    <th>TRADE ID</th>
                    <th>STOCK</th>
                    <th>SIDE</th>
                    <th>QUANTITY</th>
                    <th>PRICE</th>
                    <th>COUNTERPARTY</th>
                    <th>TIME</th>
                  </tr>
                </thead>

                <tbody>
                  {trades.slice(0, 10).map((trade) => (
                    <tr key={trade.tradeId}>
                      <td>#{trade.tradeId}</td>
                      <td>{trade.symbol}</td>

                      <td
                        className={
                          trade.side === "BUY"
                            ? "buy-text"
                            : "sell-text"
                        }
                      >
                        {trade.side}
                      </td>

                      <td>{trade.quantity}</td>
                      <td>{money(trade.executionPrice)}</td>
                      <td>#{trade.counterpartyUserId}</td>
                      <td>{trade.executedAt}</td>
                    </tr>
                  ))}

                  {trades.length === 0 && (
                    <tr>
                      <td colSpan={7} className="empty-state">
                        No trades found.
                      </td>
                    </tr>
                  )}
                </tbody>
              </table>
            </div>
          </section>


          {/* WALLET TRANSACTION HISTORY */}

          <section className="panel" id="transactions">
            <PanelHeader
              title="Wallet transaction history"
              subtitle="Your virtual deposits, withdrawals and trading settlements."
            />

            <div className="table-scroll">
              <table className="data-table">
                <thead>
                  <tr>
                    <th>TRANSACTION</th>
                    <th>TYPE</th>
                    <th>AMOUNT</th>
                    <th>REFERENCE</th>
                    <th>DATE</th>
                  </tr>
                </thead>

                <tbody>
                  {transactions.map((transaction) => (
                    <tr key={transaction.transactionId}>
                      <td>#{transaction.transactionId}</td>

                      <td>
                        <span
                          className={`status-badge ${transaction.type.toLowerCase()}`}
                        >
                          {transaction.type}
                        </span>
                      </td>

                      <td
                        className={
                          transaction.type === "DEPOSIT" ||
                          transaction.type === "SELL"
                            ? "buy-text"
                            : "sell-text"
                        }
                      >
                        {transaction.type === "DEPOSIT" ||
                        transaction.type === "SELL"
                          ? "+"
                          : "-"}
                        {money(transaction.amount)}
                      </td>

                      <td>
                        {transaction.referenceId || "—"}
                      </td>

                      <td>{transaction.createdAt}</td>
                    </tr>
                  ))}

                  {transactions.length === 0 && (
                    <tr>
                      <td colSpan={5} className="empty-state">
                        No wallet transactions yet.
                      </td>
                    </tr>
                  )}
                </tbody>
              </table>
            </div>
          </section>


          <footer className="page-footer">
            <span>TradeX Exchange Simulator</span>
            <span>C++17 · Crow · MySQL · Next.js</span>
          </footer>
        </div>
      </section>


      {/* =================================================
          WALLET DEPOSIT / WITHDRAWAL MODAL
         ================================================= */}

      {walletMode && (
        <div
          style={modalStyles.overlay}
          onMouseDown={(event) => {
            if (event.target === event.currentTarget) {
              setWalletMode(null);
              setError("");
            }
          }}
        >
          <section
            role="dialog"
            aria-modal="true"
            aria-labelledby="wallet-dialog-title"
            style={modalStyles.card}
          >
            <button
              type="button"
              aria-label="Close"
              onClick={() => {
                setWalletMode(null);
                setError("");
              }}
              style={modalStyles.close}
            >
              ×
            </button>

            <span style={modalStyles.eyebrow}>
              VIRTUAL WALLET
            </span>

            <h2 id="wallet-dialog-title" style={modalStyles.title}>
              {walletMode === "deposit"
                ? "Add virtual funds"
                : "Withdraw virtual funds"}
            </h2>

            <p style={modalStyles.description}>
              {walletMode === "deposit"
                ? "Add simulated money to your TradeX paper-trading account."
                : "Withdraw available simulated funds from your TradeX wallet."}
            </p>

            <div style={modalStyles.balanceBox}>
              <span>Available balance</span>
              <strong>
                {money(wallet?.availableBalance || "0")}
              </strong>
            </div>

            <form
              onSubmit={submitWalletOperation}
              style={{ display: "grid", gap: 16 }}
            >
              <label style={modalStyles.label}>
                Amount (₹)

                <input
                  type="number"
                  min="1"
                  max="100000"
                  step="0.01"
                  required
                  value={walletAmount}
                  onChange={(event) =>
                    setWalletAmount(event.target.value)
                  }
                  style={modalStyles.input}
                />
              </label>

              <div style={modalStyles.quickAmounts}>
                {[500, 1000, 5000, 10000].map((amount) => (
                  <button
                    type="button"
                    key={amount}
                    onClick={() =>
                      setWalletAmount(String(amount))
                    }
                    style={modalStyles.quickButton}
                  >
                    ₹{amount.toLocaleString("en-IN")}
                  </button>
                ))}
              </div>

              {walletMode === "withdraw" &&
                Number(walletAmount) >
                  Number(wallet?.availableBalance || 0) && (
                  <p style={modalStyles.inlineError}>
                    This amount exceeds your available wallet balance.
                  </p>
                )}

              {error && (
                <p role="alert" style={modalStyles.inlineError}>
                  {error}
                </p>
              )}

              <button
                type="submit"
                disabled={walletSubmitting}
                style={{
                  ...modalStyles.primaryButton,
                  opacity: walletSubmitting ? 0.65 : 1,
                }}
              >
                {walletSubmitting
                  ? "Processing..."
                  : walletMode === "deposit"
                    ? "Add virtual funds"
                    : "Withdraw virtual funds"}
              </button>
            </form>

            <p style={modalStyles.disclaimer}>
              Demo mode only. No real payment is collected and no
              funds are transferred to a bank or UPI app.
            </p>
          </section>
        </div>
      )}


      {/* =================================================
          INSUFFICIENT FUNDS / SHARES MODAL
         ================================================= */}

      {dialog && (
        <div style={modalStyles.overlay}>
          <section
            role="alertdialog"
            aria-modal="true"
            aria-labelledby="error-dialog-title"
            style={modalStyles.card}
          >
            <div style={modalStyles.warningIcon}>!</div>

            <h2 id="error-dialog-title" style={modalStyles.title}>
              {dialog.title}
            </h2>

            <p style={modalStyles.description}>
              {dialog.message}
            </p>

            <div style={{ display: "grid", gap: 10 }}>
              {dialog.action === "deposit" && (
                <button
                  style={modalStyles.primaryButton}
                  onClick={() => {
                    setDialog(null);
                    openWalletDialog("deposit");
                  }}
                >
                  Add virtual funds
                </button>
              )}

              <button
                style={modalStyles.secondaryButton}
                onClick={() => setDialog(null)}
              >
                {dialog.action === "deposit"
                  ? "Change order"
                  : "Got it"}
              </button>
            </div>
          </section>
        </div>
      )}
    </main>
  );
}


// =========================================================
// SMALL DASHBOARD COMPONENTS
// =========================================================

function Stat({
  label,
  value,
  subtitle,
}: {
  label: string;
  value: string;
  subtitle: string;
}) {
  return (
    <div className="stat-card">
      <span>{label}</span>
      <strong>{value}</strong>
      <small>{subtitle}</small>
    </div>
  );
}


function PanelHeader({
  title,
  subtitle,
}: {
  title: string;
  subtitle: string;
}) {
  return (
    <div className="panel-header">
      <div>
        <h2>{title}</h2>
        <p>{subtitle}</p>
      </div>
    </div>
  );
}


// =========================================================
// MODAL STYLES
// =========================================================

const modalStyles = {
  overlay: {
    position: "fixed" as const,
    inset: 0,
    zIndex: 1000,
    display: "grid",
    placeItems: "center",
    padding: 20,
    background: "rgba(3, 9, 20, 0.76)",
    backdropFilter: "blur(6px)",
  },

  card: {
    position: "relative" as const,
    width: "100%",
    maxWidth: 440,
    boxSizing: "border-box" as const,
    padding: "30px",
    border: "1px solid #31435c",
    borderRadius: 18,
    background: "#111d30",
    color: "#edf3fb",
    boxShadow: "0 28px 90px rgba(0,0,0,0.4)",
  },

  close: {
    position: "absolute" as const,
    top: 12,
    right: 16,
    border: 0,
    background: "transparent",
    color: "#a8b7ca",
    fontSize: 28,
    cursor: "pointer",
  },

  eyebrow: {
    color: "#70aaff",
    fontSize: 10,
    fontWeight: 800,
    letterSpacing: "0.15em",
  },

  title: {
    margin: "10px 0",
    fontSize: 24,
    lineHeight: 1.3,
  },

  description: {
    margin: "8px 0 20px",
    color: "#a9b8ca",
    fontSize: 14,
    lineHeight: 1.65,
  },

  balanceBox: {
    display: "flex",
    justifyContent: "space-between",
    alignItems: "center",
    gap: 12,
    marginBottom: 22,
    padding: 15,
    border: "1px solid #294b50",
    borderRadius: 12,
    background: "#142b2d",
    fontSize: 13,
    color: "#b3c9c9",
  },

  label: {
    display: "grid",
    gap: 9,
    fontSize: 13,
    fontWeight: 700,
  },

  input: {
    width: "100%",
    boxSizing: "border-box" as const,
    padding: "13px 14px",
    border: "1px solid #40536c",
    borderRadius: 10,
    outline: "none",
    background: "#091426",
    color: "#ffffff",
    fontSize: 16,
  },

  quickAmounts: {
    display: "flex",
    flexWrap: "wrap" as const,
    gap: 8,
  },

  quickButton: {
    border: "1px solid #43536b",
    borderRadius: 8,
    padding: "8px 12px",
    background: "#1a2940",
    color: "#d9e6f5",
    fontSize: 12,
    cursor: "pointer",
  },

  primaryButton: {
    width: "100%",
    border: 0,
    borderRadius: 10,
    padding: "14px 16px",
    background: "#2563eb",
    color: "#ffffff",
    fontWeight: 800,
    fontSize: 14,
    cursor: "pointer",
  },

  secondaryButton: {
    width: "100%",
    border: "1px solid #41536c",
    borderRadius: 10,
    padding: "13px 16px",
    background: "#18263b",
    color: "#e1eaf5",
    fontWeight: 700,
    fontSize: 14,
    cursor: "pointer",
  },

  inlineError: {
    margin: 0,
    padding: 11,
    border: "1px solid #81414b",
    borderRadius: 8,
    background: "#382129",
    color: "#ffc0c3",
    fontSize: 12,
    lineHeight: 1.5,
  },

  disclaimer: {
    margin: "20px 0 0",
    color: "#8495aa",
    fontSize: 11,
    lineHeight: 1.6,
    textAlign: "center" as const,
  },

  warningIcon: {
    display: "grid",
    placeItems: "center",
    width: 42,
    height: 42,
    marginBottom: 14,
    borderRadius: "50%",
    background: "#543a22",
    color: "#ffcb82",
    fontSize: 24,
    fontWeight: 800,
  },
};
