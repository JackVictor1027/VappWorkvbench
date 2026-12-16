#ifndef RING_BUFFER_H
#define RING_BUFFER_H
#include<array>
#include<cstddef>
#include<algorithm>
namespace vpp{

template <typename T, std::size_t Capacity>
class RingBuffer
{
public:
    // 将len长度字节数据推入环形缓冲区
    bool push(const T* data, std::size_t len){
        if(len > getFreeSize()) return false;
        for(std::size_t i=0;i<len;++i){
            m_buf[m_head] = data[i];
            m_head = (m_head + 1) % Capacity;
        }
        m_size += len;
        return true;
    }
    // 仅查看第offset个待读元素，不弹出（断帧时很关键）
    T peek(std::size_t offset) const{
        return m_buf[(m_tail+offset)%Capacity];
    }
    // 拷贝前len个元素到外部缓存（用于计算CRC与解包）
    void peekCopy(T* out, std::size_t len)const{
        for(std::size_t i=0;i<len;++i) out[i] = peek(i);
    }
    // 从环形缓冲区中删去多少字节数据
    void consume(std::size_t len){
        const std::size_t n = std::min(len,m_size);
        m_tail = (m_tail + n) % Capacity;
        m_size -= n;
    }
    // 清除缓冲区
    void clear(){
        m_tail = m_head = m_size = 0;
    }

    // 拿到缓冲区内当前所存的字节数
    std::size_t getSize() const{
        return m_size;
    }
    // 缓冲区内还可以存放多少字节
    std::size_t getFreeSize() const{
        return Capacity - m_size;
    }

private:
    std::array<T,Capacity> m_buf{};// 花括号初始化
    std::size_t m_head = 0;
    std::size_t m_tail = 0;
    std::size_t m_size = 0 ;
};

}
#endif // RING_BUFFER_H
