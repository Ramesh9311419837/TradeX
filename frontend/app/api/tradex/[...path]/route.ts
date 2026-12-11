
import { cookies } from "next/headers";

const BACKEND_URL =
  process.env.TRADEX_API_URL || "http://127.0.0.1:18080";

const AUTH_COOKIE_NAME = "tradex_token";
const NAME_COOKIE = "tradex_name";
const EMAIL_COOKIE = "tradex_email";
const AUTH_COOKIE_MAX_AGE = 60 * 60;

type RouteContext = {
  params: Promise<{
    path: string[];
  }>;
};

function jsonResponse(body: unknown, status = 200): Response {
  return new Response(JSON.stringify(body), {
    status,
    headers: {
      "Content-Type": "application/json",
      "Cache-Control": "no-store",
    },
  });
}

function getTokenSubject(token: string): number | null {
  try {
    const parts = token.split(".");
    if (parts.length !== 3) return null;

    const normalizedPayload = parts[1]
      .replace(/-/g, "+")
      .replace(/_/g, "/");

    const paddedPayload = normalizedPayload.padEnd(
      Math.ceil(normalizedPayload.length / 4) * 4,
      "="
    );

    const payload = JSON.parse(atob(paddedPayload)) as {
      sub?: unknown;
      exp?: unknown;
    };

    const userId = Number(payload.sub);
    const expiresAt = Number(payload.exp);

    if (
      !Number.isInteger(userId) ||
      userId <= 0 ||
      !Number.isFinite(expiresAt) ||
      expiresAt <= Math.floor(Date.now() / 1000)
    ) {
      return null;
    }

    return userId;
  } catch {
    return null;
  }
}

function clearAuthCookies(
  cookieStore: Awaited<ReturnType<typeof cookies>>
) {
  cookieStore.delete(AUTH_COOKIE_NAME);
  cookieStore.delete(NAME_COOKIE);
  cookieStore.delete(EMAIL_COOKIE);
}

export async function forwardRequest(
  request: Request,
  context: RouteContext
): Promise<Response> {
  try {
    const { path } = await context.params;
    const cookieStore = await cookies();

    const isLoginRequest =
      request.method === "POST" &&
      path.length === 2 &&
      path[0] === "auth" &&
      path[1] === "login";

    const isLogoutRequest =
      request.method === "POST" &&
      path.length === 2 &&
      path[0] === "auth" &&
      path[1] === "logout";

    const isSessionRequest =
      request.method === "GET" &&
      path.length === 2 &&
      path[0] === "auth" &&
      path[1] === "session";

    if (isLogoutRequest) {
      clearAuthCookies(cookieStore);

      return jsonResponse({
        success: true,
        message: "Logged out successfully.",
      });
    }

    const token = cookieStore.get(AUTH_COOKIE_NAME)?.value;

    if (isSessionRequest) {
      if (!token) {
        return jsonResponse(
          { success: false, error: "Not authenticated." },
          401
        );
      }

      const userId = getTokenSubject(token);

      if (userId === null) {
        clearAuthCookies(cookieStore);

        return jsonResponse(
          {
            success: false,
            error: "Session expired. Please sign in again.",
          },
          401
        );
      }

      // The C++ backend verifies the actual JWT signature.
      const verificationResponse = await fetch(
        `${BACKEND_URL}/api/wallet/${userId}`,
        {
          method: "GET",
          headers: {
            Authorization: `Bearer ${token}`,
          },
          cache: "no-store",
        }
      );

      if (!verificationResponse.ok) {
        if (
          verificationResponse.status === 401 ||
          verificationResponse.status === 403
        ) {
          clearAuthCookies(cookieStore);
        }

        return jsonResponse(
          {
            success: false,
            error:
              "Could not verify your TradeX session. Please sign in again.",
          },
          verificationResponse.status
        );
      }

      return jsonResponse({
        success: true,
        userId,
        name: cookieStore.get(NAME_COOKIE)?.value || "TradeX Trader",
        email: cookieStore.get(EMAIL_COOKIE)?.value || "",
      });
    }

    const backendPath = path
      .map((segment) => encodeURIComponent(segment))
      .join("/");

    const incomingUrl = new URL(request.url);

    const targetUrl =
      `${BACKEND_URL}/api/${backendPath}${incomingUrl.search}`;

    const headers = new Headers();

    headers.set("Accept", "application/json");

    const contentType = request.headers.get("content-type");

    if (contentType) {
      headers.set("Content-Type", contentType);
    }

    if (token) {
      headers.set("Authorization", `Bearer ${token}`);
    }

    const options: RequestInit = {
      method: request.method,
      headers,
      cache: "no-store",
    };

    if (request.method !== "GET" && request.method !== "HEAD") {
      options.body = await request.text();
    }

    const backendResponse = await fetch(targetUrl, options);
    const responseBody = await backendResponse.text();

    if (isLoginRequest && backendResponse.ok) {
      let loginPayload: Record<string, unknown>;

      try {
        loginPayload = JSON.parse(responseBody) as Record<string, unknown>;
      } catch {
        return jsonResponse(
          {
            success: false,
            error: "Invalid authentication server response.",
          },
          502
        );
      }

      const loginToken = loginPayload.token;
      const userName = loginPayload.name;
      const userEmail = loginPayload.email;

      if (
        typeof loginToken !== "string" ||
        loginToken.length === 0 ||
        typeof userName !== "string" ||
        typeof userEmail !== "string"
      ) {
        return jsonResponse(
          {
            success: false,
            error: "Login response is missing account information.",
          },
          502
        );
      }

      const cookieOptions = {
        httpOnly: true,
        secure: process.env.NODE_ENV === "production",
        sameSite: "lax" as const,
        path: "/",
        maxAge: AUTH_COOKIE_MAX_AGE,
      };

      cookieStore.set(AUTH_COOKIE_NAME, loginToken, cookieOptions);
      cookieStore.set(NAME_COOKIE, userName, cookieOptions);
      cookieStore.set(EMAIL_COOKIE, userEmail, cookieOptions);

      // Never expose the JWT in the browser's JSON response.
      delete loginPayload.token;

      return jsonResponse(loginPayload, backendResponse.status);
    }

    return new Response(responseBody, {
      status: backendResponse.status,
      headers: {
        "Content-Type":
          backendResponse.headers.get("content-type") ||
          "application/json",
        "Cache-Control": "no-store",
      },
    });
  } catch (error) {
    console.error("TradeX backend proxy error:", error);

    return jsonResponse(
      {
        success: false,
        error:
          "TradeX backend is unavailable. Check whether the C++ server is running.",
      },
      502
    );
  }
}

export async function GET(
  request: Request,
  context: RouteContext
): Promise<Response> {
  return forwardRequest(request, context);
}

export async function POST(
  request: Request,
  context: RouteContext
): Promise<Response> {
  return forwardRequest(request, context);
}
