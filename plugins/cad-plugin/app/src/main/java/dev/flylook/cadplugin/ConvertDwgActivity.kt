package dev.flylook.cadplugin

import android.app.Activity
import android.content.Intent
import android.os.Bundle
import android.widget.Toast
import java.io.File
import java.util.concurrent.Executors

/**
 * GPLv3 companion plugin powered by GNU LibreDWG.
 * Converts an incoming .dwg content:// Uri to ASCII .dxf and returns a readable content:// Uri.
 */
class ConvertDwgActivity : Activity() {
    companion object {
        init {
            System.loadLibrary("flycad")
        }
    }

    private external fun nativeConvertDwgToDxf(inPath: String, outPath: String): Int

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        val inputUri = intent?.data
        if (inputUri == null) {
            setResult(RESULT_CANCELED)
            finish()
            return
        }

        val executor = Executors.newSingleThreadExecutor()
        executor.execute {
            try {
                val inFile = File(cacheDir, "in_${System.currentTimeMillis()}.dwg")
                val outDir = File(cacheDir, "dxf_out").apply { mkdirs() }
                // Clean stale cached DXF outputs to avoid unbounded disk growth
                outDir.listFiles()?.forEach { old ->
                    if (old.isFile && System.currentTimeMillis() - old.lastModified() > 10 * 60 * 1000L) {
                        try { old.delete() } catch (_: Throwable) {}
                    }
                }
                val outFile = File(outDir, "out_${System.currentTimeMillis()}.dxf")

                contentResolver.openInputStream(inputUri)?.use { ins ->
                    inFile.outputStream().use { ins.copyTo(it) }
                } ?: throw IllegalStateException("无法读取输入 DWG")

                val rc = nativeConvertDwgToDxf(inFile.absolutePath, outFile.absolutePath)
                try { inFile.delete() } catch (_: Throwable) {}

                // LibreDWG may return non-zero warning codes even when producing a valid DXF
                if (outFile.exists() && outFile.length() > 256L) {
                    val outUri = DwgFileProvider.uriFor("${packageName}.provider", outFile)
                    runOnUiThread {
                        val res = Intent().apply {
                            setDataAndType(outUri, "application/dxf")
                            addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION)
                        }
                        setResult(RESULT_OK, res)
                        finish()
                    }
                } else {
                    throw IllegalStateException("LibreDWG 转换失败 (code=$rc)")
                }
            } catch (t: Throwable) {
                runOnUiThread {
                    Toast.makeText(this, t.message ?: "DWG 转换失败", Toast.LENGTH_LONG).show()
                    setResult(RESULT_CANCELED)
                    finish()
                }
            } finally {
                executor.shutdown()
            }
        }
    }
}
