package garland.milk.probe

import android.net.InetAddresses
import java.io.Closeable
import java.io.IOException
import java.net.DatagramPacket
import java.net.DatagramSocket
import java.net.Inet4Address
import java.net.InetAddress

/** Один кадр — одна UDP-датаграмма. Ошибка сети не должна останавливать замер звука. */
class WallSender(private val address: InetAddress) : Closeable {
    private val socket = DatagramSocket()

    var lastError: String? = null
        private set

    fun send(frame: ByteArray): Boolean = try {
        socket.send(DatagramPacket(frame, frame.size, address, PORT))
        lastError = null
        true
    } catch (e: IOException) {
        lastError = e.message ?: e.javaClass.simpleName
        false
    }

    override fun close() = socket.close()

    companion object {
        const val PORT = 3265

        fun parse(text: String): InetAddress? =
            if (InetAddresses.isNumericAddress(text)) {
                InetAddresses.parseNumericAddress(text) as? Inet4Address
            } else {
                null
            }
    }
}
