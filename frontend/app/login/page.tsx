
"use client";

import { useEffect, useState } from "react";
import type { FormEvent } from "react";
import Link from "next/link";
import { useRouter } from "next/navigation";

export default function LoginPage() {
  const router = useRouter();

  const [email, setEmail] = useState("");
  const [password, setPassword] = useState("");
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState("");

  useEffect(() => {
    let active = true;

    fetch("/api/tradex/auth/session", { cache: "no-store" })
      .then((response) => {
        if (active && response.ok) {
          router.replace("/");
        }
      })
      .catch(() => {
        // The user can still attempt to sign in.
      });

    return () => {
      active = false;
    };
  }, [router]);

  async function handleSubmit(event: FormEvent<HTMLFormElement>) {
    event.preventDefault();

    setError("");
    setLoading(true);

    try {
      const response = await fetch("/api/tradex/auth/login", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        cache: "no-store",
        body: JSON.stringify({
          email: email.trim(),
          password,
        }),
      });

      const data = await response.json();

      if (!response.ok || !data.success) {
        throw new Error(
          data.error || data.message || "Login failed."
        );
      }

      // The proxy has stored the JWT in an HttpOnly cookie.
      router.replace("/");
      router.refresh();
    } catch (err) {
      setError(
        err instanceof Error ? err.message : "Could not log in."
      );
    } finally {
      setLoading(false);
    }
  }

  return (
    <main style={styles.page}>
      <div style={styles.glow} />

      <section style={styles.card}>
        <Link href="/login" style={styles.brand}>
          <span style={styles.brandIcon}>T</span>

          <span>
            <strong style={styles.brandName}>TradeX</strong>
            <small style={styles.brandCaption}>
              SIMULATED EXCHANGE
            </small>
          </span>
        </Link>

        <div style={styles.headingBlock}>
          <span style={styles.eyebrow}>WELCOME BACK</span>

          <h1 style={styles.heading}>Sign in to TradeX</h1>

          <p style={styles.subtitle}>
            Access your wallet, portfolio and trading workspace.
          </p>
        </div>

        {error && (
          <div role="alert" style={styles.error}>
            {error}
          </div>
        )}

        <form onSubmit={handleSubmit} style={styles.form}>
          <label style={styles.label}>
            Email address

            <input
              style={styles.input}
              type="email"
              autoComplete="email"
              placeholder="you@example.com"
              value={email}
              onChange={(event) => setEmail(event.target.value)}
              required
            />
          </label>

          <label style={styles.label}>
            Password

            <input
              style={styles.input}
              type="password"
              autoComplete="current-password"
              placeholder="Enter your password"
              value={password}
              onChange={(event) => setPassword(event.target.value)}
              required
            />
          </label>

          <button
            style={styles.button}
            type="submit"
            disabled={loading}
          >
            {loading ? "Signing in..." : "Sign in"}
          </button>
        </form>

        <p style={styles.switchText}>
          New to TradeX?{" "}
          <Link href="/register" style={styles.link}>
            Create an account
          </Link>
        </p>

        <p style={styles.disclaimer}>
          Paper trading only. No real money or securities are involved.
        </p>
      </section>
    </main>
  );
}

const styles = {
  page: {
    minHeight: "100vh",
    display: "grid",
    placeItems: "center",
    padding: "32px 18px",
    position: "relative" as const,
    overflow: "hidden",
    background: "#080f1d",
    color: "#e8eef8",
    fontFamily: "Arial, Helvetica, sans-serif",
  },
  glow: {
    position: "absolute" as const,
    width: 520,
    height: 520,
    borderRadius: "50%",
    background: "rgba(35, 105, 190, 0.16)",
    filter: "blur(100px)",
    top: "8%",
    right: "12%",
    pointerEvents: "none" as const,
  },
  card: {
    position: "relative" as const,
    width: "100%",
    maxWidth: 450,
    boxSizing: "border-box" as const,
    padding: "38px 36px",
    border: "1px solid #25354d",
    borderRadius: 20,
    background: "rgba(15, 27, 45, 0.96)",
    boxShadow: "0 24px 80px rgba(0,0,0,0.35)",
  },
  brand: {
    display: "inline-flex",
    alignItems: "center",
    gap: 12,
    textDecoration: "none",
    color: "inherit",
  },
  brandIcon: {
    display: "grid",
    placeItems: "center",
    width: 42,
    height: 42,
    borderRadius: 12,
    background: "#2563eb",
    color: "white",
    fontSize: 23,
    fontWeight: 800,
  },
  brandName: {
    display: "block",
    fontSize: 20,
    letterSpacing: "0.02em",
  },
  brandCaption: {
    display: "block",
    marginTop: 3,
    color: "#8ca0bb",
    fontSize: 9,
    letterSpacing: "0.14em",
  },
  headingBlock: {
    marginTop: 42,
    marginBottom: 26,
  },
  eyebrow: {
    color: "#62a4ff",
    fontSize: 11,
    fontWeight: 700,
    letterSpacing: "0.15em",
  },
  heading: {
    margin: "10px 0 8px",
    fontSize: 30,
    lineHeight: 1.2,
  },
  subtitle: {
    margin: 0,
    color: "#9aabc1",
    fontSize: 14,
    lineHeight: 1.6,
  },
  form: {
    display: "grid",
    gap: 19,
  },
  label: {
    display: "grid",
    gap: 8,
    color: "#dce6f4",
    fontSize: 13,
    fontWeight: 600,
  },
  input: {
    width: "100%",
    boxSizing: "border-box" as const,
    border: "1px solid #344760",
    borderRadius: 10,
    padding: "13px 14px",
    background: "#0b1728",
    color: "#f4f7fb",
    outline: "none",
    fontSize: 14,
  },
  button: {
    marginTop: 5,
    border: 0,
    borderRadius: 10,
    padding: "14px 16px",
    background: "#2563eb",
    color: "white",
    fontWeight: 700,
    fontSize: 15,
    cursor: "pointer",
  },
  error: {
    marginBottom: 18,
    padding: "11px 13px",
    border: "1px solid #783b43",
    borderRadius: 9,
    background: "#351c25",
    color: "#ffb9bd",
    fontSize: 13,
  },
  switchText: {
    margin: "24px 0 0",
    textAlign: "center" as const,
    color: "#9aabc1",
    fontSize: 13,
  },
  link: {
    color: "#75adff",
    fontWeight: 700,
    textDecoration: "none",
  },
  disclaimer: {
    margin: "28px 0 0",
    paddingTop: 18,
    borderTop: "1px solid #27364b",
    color: "#71849e",
    fontSize: 11,
    lineHeight: 1.5,
    textAlign: "center" as const,
  },
};
