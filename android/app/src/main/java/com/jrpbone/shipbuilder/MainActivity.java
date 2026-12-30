package com.jrpbone.shipbuilder;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Bundle;
import android.util.Base64;
import android.util.Log;
import android.view.View;
import android.view.WindowManager;
import android.webkit.ConsoleMessage;
import android.webkit.JavascriptInterface;
import android.webkit.RenderProcessGoneDetail;
import android.webkit.ValueCallback;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.Toast;

import java.io.ByteArrayInputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.util.HashMap;
import java.util.Map;

/** Shows the pages of the ship builder, which are inside the app. It does not use the internet. */
public class MainActivity extends Activity
{
    private static final String TAG = "ShipBuilder";
    // This address does not exist. The files of the app answer to it.
    private static final String HOST = "builder.example";
    private static final int CHOOSE = 1;
    private static final int SAVE = 2;

    private WebView web;
    private ValueCallback<Uri[]> chosen;
    private byte[] copy;

    @Override
    protected void onCreate(Bundle state)
    {
        super.onCreate(state);
        // A deck needs a minute or more.
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        open();
    }

    private void open()
    {
        web = new WebView(this);
        WebSettings settings = web.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        settings.setAllowFileAccess(false);
        settings.setAllowContentAccess(false);
        settings.setSupportZoom(false);
        settings.setTextZoom(100);
        web.setOverScrollMode(View.OVER_SCROLL_NEVER);
        web.addJavascriptInterface(new Bridge(), "App");
        web.setWebViewClient(new Client());
        web.setWebChromeClient(new WebChromeClient()
        {
            @Override
            public boolean onShowFileChooser(WebView view, ValueCallback<Uri[]> callback, FileChooserParams params)
            {
                if (chosen != null)
                    chosen.onReceiveValue(null);
                chosen = callback;
                String[] types = params.getAcceptTypes();
                boolean picture = types != null && types.length > 0 && types[0].startsWith("image");
                Intent intent = new Intent(Intent.ACTION_GET_CONTENT);
                intent.addCategory(Intent.CATEGORY_OPENABLE);
                intent.setType(picture ? "image/*" : "*/*");
                try
                {
                    startActivityForResult(Intent.createChooser(intent, "Choose a file"), CHOOSE);
                }
                catch (RuntimeException e)
                {
                    chosen = null;
                    return false;
                }
                return true;
            }

            @Override
            public boolean onConsoleMessage(ConsoleMessage m)
            {
                Log.i(TAG, m.message() + " (" + m.sourceId() + ":" + m.lineNumber() + ")");
                return true;
            }
        });
        setContentView(web);
        web.loadUrl("https://" + HOST + "/index.html");
    }

    @Override
    protected void onDestroy()
    {
        web.destroy();
        super.onDestroy();
    }

    // The page first closes what is open in it.
    @Override
    public void onBackPressed()
    {
        web.evaluateJavascript("window.appBack?appBack():0", new ValueCallback<String>()
        {
            @Override
            public void onReceiveValue(String value)
            {
                if (!"1".equals(value))
                    moveTaskToBack(true);
            }
        });
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data)
    {
        super.onActivityResult(request, result, data);
        Uri uri = result == RESULT_OK && data != null ? data.getData() : null;
        if (request == CHOOSE && chosen != null)
        {
            chosen.onReceiveValue(uri == null ? null : new Uri[] {uri});
            chosen = null;
        }
        else if (request == SAVE)
        {
            byte[] bytes = copy;
            copy = null;
            if (uri == null || bytes == null)
                return;
            String message = "Saved";
            try (OutputStream output = getContentResolver().openOutputStream(uri))
            {
                output.write(bytes);
            }
            catch (IOException | RuntimeException e)
            {
                Log.e(TAG, "Not saved", e);
                message = "It could not be saved";
            }
            Toast.makeText(this, message, Toast.LENGTH_LONG).show();
        }
    }

    private class Bridge
    {
        @JavascriptInterface
        public void save(final String name, String text)
        {
            final byte[] bytes = Base64.decode(text, Base64.DEFAULT);
            runOnUiThread(new Runnable()
            {
                @Override
                public void run()
                {
                    copy = bytes;
                    Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT);
                    intent.addCategory(Intent.CATEGORY_OPENABLE);
                    intent.setType("application/zip");
                    intent.putExtra(Intent.EXTRA_TITLE, name);
                    try
                    {
                        startActivityForResult(intent, SAVE);
                    }
                    catch (RuntimeException e)
                    {
                        Toast.makeText(MainActivity.this, "There is no app to save files", Toast.LENGTH_LONG).show();
                    }
                }
            });
        }
    }

    private class Client extends WebViewClient
    {
        @Override
        public WebResourceResponse shouldInterceptRequest(WebView view, WebResourceRequest request)
        {
            Uri uri = request.getUrl();
            if (!HOST.equals(uri.getHost()))
                return null;
            String path = uri.getPath();
            try
            {
                if (path == null || path.contains(".."))
                    throw new IOException("bad path");
                Map<String, String> headers = new HashMap<>();
                headers.put("Cache-Control", "no-store");
                return new WebResourceResponse(type(path), path.endsWith(".html") ? "utf-8" : null, 200, "OK", headers,
                    getAssets().open(path.substring(1)));
            }
            catch (IOException e)
            {
                Log.w(TAG, "Missing " + path);
                return new WebResourceResponse("text/plain", "utf-8", 404, "Not Found", new HashMap<String, String>(),
                    new ByteArrayInputStream(new byte[0]));
            }
        }

        // Out of memory. The design was saved, so start the page again.
        @Override
        public boolean onRenderProcessGone(WebView view, RenderProcessGoneDetail detail)
        {
            Toast.makeText(MainActivity.this, "The page stopped, probably out of memory. Your design is saved.",
                Toast.LENGTH_LONG).show();
            view.destroy();
            open();
            return true;
        }

        private String type(String path)
        {
            String[][] types = {{".html", "text/html"}, {".js", "text/javascript"}, {".mjs", "text/javascript"},
                {".json", "application/json"}, {".png", "image/png"}, {".webp", "image/webp"},
                {".wasm", "application/wasm"}, {".woff2", "font/woff2"}, {".txt", "text/plain"}};
            for (String[] t : types)
                if (path.endsWith(t[0]))
                    return t[1];
            return "application/octet-stream";
        }
    }
}
