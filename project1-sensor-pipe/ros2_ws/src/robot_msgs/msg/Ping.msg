# Step 7: a numbered test message.
uint32 number                  # 1, 2, 3... so the receiver can see exactly which ones are missing
builtin_interfaces/Time sent   # when it left the sender, to measure the delay
uint8[] payload                # filler bytes, to choose the message size
